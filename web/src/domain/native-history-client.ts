import { HISTORY_MAX_PAGE_BYTES, parseHistoryPage } from "./native-history"
import { withNativeRequestTimeout } from "./native-request-timeout"

export type HistoryPage = {
  raw: string
  records: ReturnType<typeof parseHistoryPage>
  olderCursor: string | null
  olderUnavailable: boolean
}

export function validHistoryCursor(value: string) {
  return (
    /^[0-9a-f]{8}:[1-9][0-9]{0,9}$/.test(value) &&
    Number(value.slice(9)) <= 2147483647
  )
}

// The device publishes a bounded complete-record snapshot, never a path or a write API.
export async function readNativeHistory(
  signal: AbortSignal,
  cursor?: string
): Promise<HistoryPage | null> {
  if (cursor && !validHistoryCursor(cursor)) throw new Error("Invalid history cursor")
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch("/api/v1/history/recent", {
        method: "GET",
        cache: "no-store",
        credentials: "omit",
        redirect: "error",
        signal: requestSignal,
        headers: {
          Accept: "application/x-ndjson",
          ...(cursor ? { "X-BloomML-History-Cursor": cursor } : {}),
        },
      })
      if (response.status === 503) return null
      if (
        !response.ok ||
        !response.headers
          .get("content-type")
          ?.includes("application/x-ndjson") ||
        !response.body
      )
        throw new Error("SD history request failed")
      const reader = response.body.getReader()
      const decoder = new TextDecoder("utf-8", { fatal: true })
      let raw = "",
        size = 0
      try {
        for (;;) {
          const { value, done } = await reader.read()
          if (done) break
          size += value.byteLength
          if (size > HISTORY_MAX_PAGE_BYTES) {
            await reader.cancel()
            throw new Error("SD history page too large")
          }
          raw += decoder.decode(value, { stream: true })
        }
        raw += decoder.decode()
      } finally {
        reader.releaseLock()
      }
      const older = response.headers.get("X-BloomML-History-Older")
      if (cursor && (response.headers.get("X-BloomML-History-Page") !== cursor || older === null))
        throw new Error("Unconfirmed history page")
      if (older !== null && older !== "end" && older !== "unavailable" && !validHistoryCursor(older))
        throw new Error("Invalid history response cursor")
      if (cursor && older !== null && validHistoryCursor(older) &&
          (older.slice(0, 9) !== cursor.slice(0, 9) ||
           Number(older.slice(9)) >= Number(cursor.slice(9))))
        throw new Error("Non-progressing history cursor")
      return {
        raw,
        records: parseHistoryPage(raw),
        olderCursor: older && validHistoryCursor(older) ? older : null,
        olderUnavailable: older === "unavailable",
      }
    },
    signal
  )
}
