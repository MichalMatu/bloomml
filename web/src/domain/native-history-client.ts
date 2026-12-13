import { HISTORY_MAX_PAGE_BYTES, parseHistoryPage } from "./native-history"
import { withNativeRequestTimeout } from "./native-request-timeout"

export type HistoryPage = {
  raw: string
  records: ReturnType<typeof parseHistoryPage>
}

// The device publishes a bounded complete-record snapshot, never a path or a write API.
export async function readNativeHistory(
  signal: AbortSignal
): Promise<HistoryPage | null> {
  return withNativeRequestTimeout(
    4000,
    async (requestSignal) => {
      const response = await fetch("/api/v1/history/recent", {
        method: "GET",
        cache: "no-store",
        credentials: "omit",
        redirect: "error",
        signal: requestSignal,
        headers: { Accept: "application/x-ndjson" },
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
      return { raw, records: parseHistoryPage(raw) }
    },
    signal
  )
}
