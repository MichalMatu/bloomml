import { describe, expect, it } from "vitest"
import { decodeSockets, socketEvidence } from "./native-sockets"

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
