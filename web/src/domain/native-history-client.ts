import { HISTORY_MAX_PAGE_BYTES, parseHistoryPage } from "./native-history"
import { withNativeRequestTimeout } from "./native-request-timeout"

export type HistoryPage = {
  raw: string
  records: ReturnType<typeof parseHistoryPage>
  olderCursor: string | null
  olderUnavailable: boolean
  requestedCursor: string | null
  sessions: string[] | null
}

function sessionId(value: unknown): value is string {
  return typeof value === "string" && value.length === 8 && /^[0-9a-f]{8}$/.test(value)
}

function recordCursor(value: string) {
  return (
    value === value.trim() &&
    /^[0-9a-f]{8}:[1-9][0-9]{0,9}$/.test(value) &&
    Number(value.slice(9)) <= 2147483647
  )
}

export function validHistoryCursor(value: string) {
  return (
    recordCursor(value) ||
    value === "catalog:start" ||
    (value.startsWith("catalog:") && sessionId(value.slice(8))) ||
    (value.length === 15 && value.endsWith(":latest") && sessionId(value.slice(0, 8)))
  )
}

function parseCatalog(raw: string, cursor: string, older: string | null) {
  if (raw && !raw.endsWith("\n")) throw new Error("Incomplete session catalog")
  const lines = raw ? raw.slice(0, -1).split("\n") : []
  if (lines.length > 32) throw new Error("Oversize session catalog")
  let previous = cursor === "catalog:start" ? "" : cursor.slice(8)
  const ids = lines.map((line) => {
    const row: unknown = JSON.parse(line)
    if (!row || typeof row !== "object" || Object.keys(row).length !== 1 ||
        !("id" in row) || !sessionId(row.id) || row.id <= previous)
      throw new Error("Invalid session catalog")
    previous = row.id
    return row.id
  })
  if (older !== "end" &&
      (ids.length !== 32 || older !== "catalog:" + previous))
    throw new Error("Non-progressing session catalog")
  return ids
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
      if (cursor?.startsWith("catalog:")) {
        const sessions = parseCatalog(raw, cursor, older)
        return {
          raw: "",
          records: [],
          olderCursor: older === "end" ? null : older,
          olderUnavailable: false,
          requestedCursor: cursor,
          sessions,
        }
      }
      if (older !== null && older !== "end" && older !== "unavailable" && !recordCursor(older))
        throw new Error("Invalid history response cursor")
      if (cursor && older !== null && recordCursor(older) &&
          (older.slice(0, 9) !== cursor.slice(0, 9) ||
           (recordCursor(cursor) && Number(older.slice(9)) >= Number(cursor.slice(9)))))
        throw new Error("Non-progressing history cursor")
      return {
        raw,
        records: parseHistoryPage(raw),
        olderCursor: older && recordCursor(older) ? older : null,
        olderUnavailable: older === "unavailable",
        requestedCursor: cursor ?? null,
        sessions: null,
      }
    },
    signal
  )
}
