import { HISTORY_MAX_PAGE_BYTES, parseHistoryPage } from "./native-history"
import { withNativeRequestTimeout } from "./native-request-timeout"

export type HistoryPage = {
  raw: string
  records: ReturnType<typeof parseHistoryPage>
  olderCursor: string | null
  olderUnavailable: boolean
  reachedStart: boolean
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
          reachedStart: older === "end",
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
        reachedStart: older === "end",
        requestedCursor: cursor ?? null,
        sessions: null,
      }
    },
    signal
  )
}

export const HISTORY_EXPORT_MAX_BYTES = 32 * 1024 * 1024
export type HistoryExportProgress = { bytes: number; sessions: number }

function checkCancelled(signal: AbortSignal) {
  if (signal.aborted) throw new DOMException("Export cancelled", "AbortError")
}

function retryDelay(signal: AbortSignal) {
  checkCancelled(signal)
  return new Promise<void>((resolve, reject) => {
    const abort = () => {
      clearTimeout(timer)
      reject(new DOMException("Export cancelled", "AbortError"))
    }
    const timer = setTimeout(() => {
      signal.removeEventListener("abort", abort)
      resolve()
    }, 1000)
    signal.addEventListener("abort", abort, { once: true })
  })
}

// The logger has one asynchronous SD mailbox; a retained catalog can take
// longer than a recent page. Browsing and export share the same bounded wait.
export async function readReadyNativeHistory(signal: AbortSignal, cursor?: string) {
  for (let attempt = 0; attempt < 60; ++attempt) {
    checkCancelled(signal)
    const page = await readNativeHistory(signal, cursor)
    checkCancelled(signal)
    if (page) return page
    if (attempt < 59) await retryDelay(signal)
  }
  throw new Error("SD history page unavailable")
}

// Export complete records in their original order within each session. The
// session catalog is traversed by ID, not time; a live archive is not an
// atomic snapshot across sessions. Only return a Blob after all requested
// pages have reached a confirmed beginning. Bound browser memory separately
// from the existing 16 KiB device page.
export async function collectNativeHistory(
  signal: AbortSignal,
  selection: { archive: true } | { session?: string },
  progress: (value: HistoryExportProgress) => void = () => {},
  maxBytes = HISTORY_EXPORT_MAX_BYTES
): Promise<Blob> {
  const parts: Blob[] = []
  let bytes = 0
  let sessions = 0
  let reads = 0
  const limit = Math.min(maxBytes, HISTORY_EXPORT_MAX_BYTES)
  async function read(cursor?: string) {
    if (++reads > 8192) throw new Error("Archive page limit reached")
    return readReadyNativeHistory(signal, cursor)
  }
  async function appendSession(session?: string) {
    if (session !== undefined && !sessionId(session))
      throw new Error("Invalid SD session")
    const pages: Blob[] = []
    let cursor = session === undefined ? undefined : session + ":latest"
    let expectedSession = session
    for (;;) {
      const page = await read(cursor)
      if (page.sessions !== null || !page.raw || page.olderUnavailable ||
          (!page.olderCursor && !page.reachedStart))
        throw new Error("Incomplete SD session")
      const part = new Blob([page.raw])
      if (cursor && recordCursor(cursor)) {
        const end = Number(cursor.slice(9))
        const olderEnd = page.olderCursor ? Number(page.olderCursor.slice(9)) : 0
        if (end - olderEnd !== part.size)
          throw new Error("SD page byte range mismatch")
      }
      if (page.olderCursor) expectedSession ??= page.olderCursor.slice(0, 8)
      bytes += part.size
      if (bytes > limit)
        throw new Error("Export exceeds the 32 MiB browser limit. Export smaller sessions or pages.")
      pages.push(part)
      progress({ bytes, sessions })
      if (page.reachedStart) {
        const header: unknown = JSON.parse(page.raw.slice(0, page.raw.indexOf("\n")))
        if (!header || typeof header !== "object" ||
            !("t" in header) || header.t !== "session" ||
            !("schema" in header) || header.schema !== "growbox-log-v3" ||
            !("backend" in header) || header.backend !== "sd" ||
            !("sid" in header) || !sessionId(header.sid) ||
            (expectedSession !== undefined && header.sid !== expectedSession))
          throw new Error("SD session header mismatch")
        break
      }
      cursor = page.olderCursor ?? undefined
    }
    parts.push(...pages.reverse())
    ++sessions
    progress({ bytes, sessions })
  }
  if ("archive" in selection) {
    let cursor: string | null = "catalog:start"
    while (cursor !== null) {
      const catalog = await read(cursor)
      if (catalog.sessions === null || (!catalog.olderCursor && !catalog.reachedStart))
        throw new Error("Incomplete SD catalog")
      for (const id of catalog.sessions) await appendSession(id)
      cursor = catalog.olderCursor
    }
  } else {
    await appendSession(selection.session)
  }
  checkCancelled(signal)
  return new Blob(parts, { type: "application/x-ndjson" })
}
