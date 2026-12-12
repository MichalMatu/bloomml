import { describe, it, expect } from "vitest"
import { createDefaultIpoProfile, validateIpoProfile } from "./ipo-profile"
import { editProcessInput, processInputChoices } from "./ipo-process-inputs"

describe("shared process input editor", () => {
  it("adds a compatible backup to the same signal used by other processes", () => {
    const profile = createDefaultIpoProfile()
    const process = profile.processes.find((p) => p.kind === "temperature")!
    expect(
      processInputChoices(profile, "inside.temperature_c", 1).map(
        (c) => c.value
      )
    ).toContain("scd41|temperature_c")
    const next = editProcessInput(
      profile,
      process,
      "inside.temperature_c",
      1,
      "scd41|temperature_c"
    )!
    expect(
      next.signals.find((s) => s.role === "inside.temperature_c")?.sources
    ).toEqual([
      { device_id: "tp357", channel: "temperature_c" },
      { device_id: "scd41", channel: "temperature_c" },
    ])
    expect(next.processes).toBe(profile.processes)
    expect(next.links).toBe(profile.links)
    expect(validateIpoProfile(next)).toEqual([])
    expect(
      profile.signals.find((s) => s.role === "inside.temperature_c")?.sources
    ).toHaveLength(1)
  })
  it("rejects duplicate, incompatible, occupied and unrelated roles", () => {
    const profile = createDefaultIpoProfile()
    const process = profile.processes.find((p) => p.kind === "temperature")!
    expect(
      editProcessInput(
        profile,
        process,
        "inside.temperature_c",
        1,
        "tp357|temperature_c"
      )
    ).toBeNull()
    expect(
      editProcessInput(
        profile,
        process,
        "inside.temperature_c",
        1,
        "xiaomi|temperature_c"
      )
    ).toBeNull()
    expect(
      editProcessInput(
        profile,
        process,
        "inside.temperature_c",
        1,
        "scd41|co2_ppm"
      )
    ).toBeNull()
    expect(
      editProcessInput(profile, process, "clock.time", 0, "none")
    ).toBeNull()
  })
  it("removes a draft source without removing a device or unrelated mappings", () => {
    const profile = createDefaultIpoProfile()
    const process = profile.processes.find((p) => p.kind === "humidity")!
    const next = editProcessInput(
      profile,
      process,
      "inside.humidity_pct",
      0,
      "none"
    )!
    expect(next.devices).toBe(profile.devices)
    expect(
      next.signals.find((s) => s.role === "inside.humidity_pct")?.sources
    ).toEqual([])
    expect(next.signals.find((s) => s.role === "inside.temperature_c")).toBe(
      profile.signals.find((s) => s.role === "inside.temperature_c")
    )
  })
  it("does not offer disabled sensors or modify protected process inputs", () => {
    const profile = createDefaultIpoProfile()
    profile.devices.find((d) => d.id === "scd41")!.enabled = false
    expect(processInputChoices(profile, "inside.temperature_c", 1)).toEqual([])
    const process = profile.processes.find((p) => p.kind === "co2_safety")!
    expect(
      editProcessInput(profile, process, "inside.co2_ppm", 0, "none")
    ).toBeNull()
  })
})
