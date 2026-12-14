import { describe, expect, it } from "vitest"
import { createDefaultIpoProfile } from "./ipo-profile"
import {
  removeDraftDevice,
  updateDraftSignalSource,
  removeDraftActuator,
  removeDraftProcessLinks,
  removeDraftLink,
  nextProfileId,
} from "./ipo-draft-graph"

describe("offline IPO draft graph mutations", () => {
  it("allocates the first unused ID without changing existing IDs", () => {
    const ids = ["device_1", "device_3", "output_2"]
    expect(nextProfileId("device_", ids)).toBe("device_2")
    expect(nextProfileId("output_", ids)).toBe("output_1")
    expect(nextProfileId("process_", [])).toBe("process_1")
    expect(ids).toEqual(["device_1", "device_3", "output_2"])
  })
  it("removes a device and exactly its dependent actuators and links", () => {
    const source = createDefaultIpoProfile()
    const before = structuredClone(source)
    const result = removeDraftDevice(source, "fan_socket")
    expect(result.devices.map((d) => d.id)).not.toContain("fan_socket")
    expect(result.actuators.map((a) => a.id)).toEqual(["lamp", "humidifier"])
    expect(result.links).toEqual(
      before.links.filter((l) => l.actuator_id !== "exhaust")
    )
    expect(result.signals).toEqual(before.signals)
    expect(result.processes).toEqual(before.processes)
    expect(result.control).toEqual(before.control)
    expect(result.deployment_status).toBe("draft_not_applied")
    expect(source).toEqual(before)
  })
  it("removes signal sources belonging to a removed sensor only", () => {
    const source = createDefaultIpoProfile()
    const result = removeDraftDevice(source, "tp357")
    expect(result.signals).toEqual(
      source.signals.map((s) => ({
        ...s,
        sources: s.sources.filter((v) => v.device_id !== "tp357"),
      }))
    )
    expect(result.actuators).toEqual(source.actuators)
    expect(result.links).toEqual(source.links)
  })
  it("preserves source priority and compacts after removal", () => {
    const source = createDefaultIpoProfile()
    const before = structuredClone(source)
    const role = "inside.temperature_c"
    const added = updateDraftSignalSource(
      source,
      role,
      1,
      "xiaomi|temperature_c"
    )
    expect(added.signals.find((s) => s.role === role)?.sources).toEqual([
      { device_id: "tp357", channel: "temperature_c" },
      { device_id: "xiaomi", channel: "temperature_c" },
    ])
    const removed = updateDraftSignalSource(added, role, 0, "none")
    expect(removed.signals.find((s) => s.role === role)?.sources).toEqual([
      { device_id: "xiaomi", channel: "temperature_c" },
    ])
    expect(removed.signals.filter((s) => s.role !== role)).toEqual(
      before.signals.filter((s) => s.role !== role)
    )
    expect(source).toEqual(before)
  })
  it("keeps all unrelated graph edges when removing an actuator", () => {
    const source = createDefaultIpoProfile()
    const before = structuredClone(source)
    const result = removeDraftActuator(source, "exhaust")
    expect(result.actuators).toEqual(
      before.actuators.filter((a) => a.id !== "exhaust")
    )
    expect(result.links).toEqual(
      before.links.filter((l) => l.actuator_id !== "exhaust")
    )
    expect(result.devices).toEqual(before.devices)
    expect(result.processes).toEqual(before.processes)
    expect(source).toEqual(before)
  })
  it("removes an unprotected process and its edges without removing actuators", () => {
    const source = createDefaultIpoProfile()
    const before = structuredClone(source)
    const result = removeDraftProcessLinks(source, "humidity")
    expect(result.processes).toEqual(
      before.processes.filter((p) => p.id !== "humidity")
    )
    expect(result.links).toEqual(
      before.links.filter((l) => l.process_id !== "humidity")
    )
    expect(result.actuators).toEqual(before.actuators)
    expect(source).toEqual(before)
  })
  it("removes only the selected link by index", () => {
    const source = createDefaultIpoProfile()
    const before = structuredClone(source)
    expect(removeDraftLink(source, 1)).toEqual({
      ...before,
      links: before.links.filter((_, i) => i !== 1),
    })
    expect(source).toEqual(before)
  })
})
