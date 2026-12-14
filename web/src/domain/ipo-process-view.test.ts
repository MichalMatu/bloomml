import { describe, expect, it } from "vitest"
import { createDefaultIpoProfile } from "./ipo-profile"
import { addDraftProcessLink } from "./ipo-process-view"

describe("processing consumes semantic inputs and compatible outputs", () => {
  it("allows a compatible output to serve different processes, but no duplicate link", () => {
    const p = createDefaultIpoProfile()
    const process = p.processes.find((p) => p.kind === "temperature")!
    p.links = p.links.filter((l) => l.process_id !== process.id)
    const next = addDraftProcessLink(p, process.id, "exhaust")!
    expect(next.links.filter((l) => l.actuator_id === "exhaust").length).toBe(3)
    expect(addDraftProcessLink(next, process.id, "exhaust")).toBeNull()
    expect(addDraftProcessLink(p, process.id, "lamp")).toBeNull()
    expect(addDraftProcessLink(p, "unknown", "exhaust")).toBeNull()
    expect(next.devices).toBe(p.devices)
    expect(next.signals).toBe(p.signals)
  })
})
