import { NativeSessionExpired } from "./native-session"
import { withNativeRequestTimeout } from "./native-request-timeout"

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

// Local lab API reports the exact still-unused command separately from
// transport readiness. Missing or malformed grant is never a permission.
export type LocalRfInventory = {
  sockets: NativeSocket[]
  grant: Extract<SocketAction, { action: "set" }> | null
}

export function decodeLocalRfInventory(value: unknown): LocalRfInventory {
  const sockets = decodeSockets(value)
  if (sockets.some(socket => socket.transport !== "rf433" ||
      !["rf433-1", "rf433-2", "rf433-3"].includes(socket.id)))
    throw new Error("Invalid local RF inventory")
  if (!object(value)) throw new Error("Invalid local RF inventory")
  const grant = value.local_rf_grant
  if (grant === null || grant === undefined) return { sockets, grant: null }
  if (!object(grant) || Object.keys(grant).length !== 3 ||
      grant.action !== "set" || (grant.state !== "on" && grant.state !== "off") ||
      typeof grant.id !== "string" || !sockets.some(socket => socket.id === grant.id))
    throw new Error("Invalid local RF command grant")
  return { sockets, grant: { id: grant.id, action: "set", state: grant.state } }
}

export function localRfCommandAvailable(inventory: LocalRfInventory, id: string, state: SocketState): boolean {
  const socket = inventory.sockets.find(entry => entry.id === id)
  return socket?.switch_ready === true && socket.operation !== "pending" &&
    inventory.grant?.id === id && inventory.grant.state === state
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


// Lab-only same-origin transport. The firmware remains the authority for
// the exact command, even when a previously read grant is displayed.
export async function requestLocalRfSockets(
  signal: AbortSignal,
  action?: Extract<SocketAction, { action: "set" }>,
): Promise<LocalRfInventory> {
  if (window.location.protocol !== "http:") throw new Error("Local HTTP required")
  return withNativeRequestTimeout(4000, async requestSignal => {
    const response = await fetch("/api/v1/sockets", {
      method: action ? "POST" : "GET",
      credentials: "omit",
      redirect: "error",
      cache: "no-store",
      signal: requestSignal,
      headers: action ? { "Content-Type": "application/json" } : { Accept: "application/json" },
      body: action ? JSON.stringify({ id: action.id, action: "set", state: action.state }) : undefined,
    })
    if (!response.ok || !response.headers.get("content-type")?.includes("application/json"))
      throw new Error("Local RF command unavailable")
    return decodeLocalRfInventory(await response.json())
  }, signal)
}
