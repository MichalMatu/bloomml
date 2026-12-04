import { NativeSessionExpired } from "./native-session"

export type SocketState = "on" | "off"

export type NativeSocket = {
  id: string
  name: string
  transport: "shelly" | "rf433"
  switch_ready: boolean
  reported_state: SocketState | null
  last_command: SocketState | null
  signal: "sent" | "observed" | null
  operation: "idle" | "pending" | "completed" | "failed"
}

export type SocketAction =
  | { id: string; action: "set"; state: SocketState }
  | { id: string; action: "rename"; name: string }

const state = (value: unknown) => value === null || value === "on" || value === "off"
const object = (value: unknown): value is Record<string, unknown> =>
  typeof value === "object" && value !== null && !Array.isArray(value)

export function decodeSockets(value: unknown): NativeSocket[] {
  if (!object(value) || !Array.isArray(value.sockets) || value.sockets.length > 32)
    throw new Error("Invalid socket inventory")
  const ids = new Set<string>()
  return value.sockets.map((entry: unknown): NativeSocket => {
    if (!object(entry) || typeof entry.id !== "string" || !entry.id ||
        entry.id.length > 64 || ids.has(entry.id) ||
        typeof entry.name !== "string" || entry.name.length > 64 ||
        typeof entry.switch_ready !== "boolean" ||
        (entry.transport !== "shelly" && entry.transport !== "rf433") ||
        !state(entry.reported_state) || !state(entry.last_command) ||
        (entry.signal !== null && entry.signal !== "sent" && entry.signal !== "observed") ||
        (entry.operation !== "idle" && entry.operation !== "pending" &&
         entry.operation !== "completed" && entry.operation !== "failed") ||
        (entry.transport === "rf433" && entry.reported_state !== null) ||
        (entry.transport === "shelly" && entry.signal !== null))
      throw new Error("Invalid socket entry")
    ids.add(entry.id)
    return {
      id: entry.id, name: entry.name, transport: entry.transport,
      switch_ready: entry.switch_ready,
      reported_state: entry.reported_state as SocketState | null,
      last_command: entry.last_command as SocketState | null,
      signal: entry.signal, operation: entry.operation,
    }
  })
}

export function socketEvidence(socket: NativeSocket): string {
  if (socket.transport === "shelly")
    return socket.reported_state === null ? "Relay state unknown" :
      "Reported relay: " + socket.reported_state.toUpperCase()
  if (socket.signal === null) return "Socket state unknown"
  return (socket.signal === "observed" ? "RF signal observed" : "RF signal sent") +
    " · socket state unknown"
}

// One same-origin request per explicit operator action. No automatic retries,
// optimistic device state or direct browser communication with a socket.
export async function requestSockets(action?: SocketAction): Promise<NativeSocket[]> {
  if (window.location.protocol !== "https:") throw new Error("HTTPS required")
  const response = await fetch("/api/v1/sockets", {
    method: action ? "POST" : "GET",
    credentials: "same-origin",
    redirect: "error",
    cache: "no-store",
    signal: AbortSignal.timeout(15000),
    headers: action ? { "Content-Type": "application/json" } : { Accept: "application/json" },
    body: action ? JSON.stringify(action) : undefined,
  })
  if (response.status === 401) throw new NativeSessionExpired()
  if (!response.ok || !response.headers.get("content-type")?.includes("application/json"))
    throw new Error("Socket API unavailable")
  return decodeSockets(await response.json())
}
