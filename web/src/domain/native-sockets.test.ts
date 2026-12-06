import { describe, expect, it } from "vitest"
import { decodeLocalRfInventory, decodeSockets, localRfCommandAvailable, socketEvidence } from "./native-sockets"

const shelly = {
  id: "shelly-channel-1", name: "", transport: "shelly",
  switch_ready: true, reported_state: "off", last_command: null, signal: null, operation: "idle",
}
const rf = {
  id: "rf-channel-1", name: "Fan", transport: "rf433",
  switch_ready: true, reported_state: null, last_command: "on", signal: "sent", operation: "completed",
}

describe("native socket inventory", () => {
  it("uses configured physical IDs before role assignment", () => {
    const sockets = decodeSockets({ sockets: [shelly, rf] })
    expect(sockets.map(socket => socket.id)).toEqual([shelly.id, rf.id])
    expect(socketEvidence(sockets[0])).toBe("Reported relay: OFF")
    expect(socketEvidence(sockets[1])).toBe("RF signal sent · socket state unknown")
  })

  it("does not claim RF receiver evidence is socket state", () => {
    const [socket] = decodeSockets({ sockets: [{ ...rf, signal: "observed" }] })
    expect(socketEvidence(socket)).toBe("RF signal observed · socket state unknown")
    expect(() => decodeSockets({ sockets: [{ ...rf, reported_state: "on" }] })).toThrow()
  })

  it("rejects ambiguous or malformed inventory instead of inventing devices", () => {
    expect(decodeSockets({ sockets: [] })).toEqual([])
    expect(() => decodeSockets({ sockets: [shelly, shelly] })).toThrow()
    expect(() => decodeSockets({ sockets: [{ ...shelly, switch_ready: "yes" }] })).toThrow()
    expect(() => decodeSockets({ sockets: [{ ...shelly, signal: "sent" }] })).toThrow()
    expect(() => decodeSockets({})).toThrow()
  })
})


describe("local RF exact command projection", () => {
  const sockets = [1, 2, 3].map(id => ({ ...rf, id: "rf433-" + id }))
  const grant = { id: "rf433-1", action: "set", state: "off" }
  it("only exposes the exact state and endpoint, not all transport-ready sockets", () => {
    const view = decodeLocalRfInventory({ sockets, local_rf_grant: grant })
    expect(localRfCommandAvailable(view, "rf433-1", "off")).toBe(true)
    expect(localRfCommandAvailable(view, "rf433-1", "on")).toBe(false)
    expect(localRfCommandAvailable(view, "rf433-2", "off")).toBe(false)
    expect(localRfCommandAvailable(view, "rf433-3", "off")).toBe(false)
  })
  it("fails closed for missing, consumed, invalid and transport-not-ready grants", () => {
    for (const local_rf_grant of [undefined, null]) {
      const view = decodeLocalRfInventory({ sockets, local_rf_grant })
      expect(localRfCommandAvailable(view, "rf433-1", "off")).toBe(false)
    }
    for (const local_rf_grant of [{ ...grant, id: "rf433-4" }, { ...grant, state: "toggle" }, { ...grant, action: "rename" }])
      expect(() => decodeLocalRfInventory({ sockets, local_rf_grant })).toThrow()
    expect(() => decodeLocalRfInventory({ sockets: [shelly], local_rf_grant: null })).toThrow()
    const unavailable = decodeLocalRfInventory({ sockets: sockets.map(socket => ({ ...socket, switch_ready: false })), local_rf_grant: grant })
    expect(localRfCommandAvailable(unavailable, "rf433-1", "off")).toBe(false)
  })
})
