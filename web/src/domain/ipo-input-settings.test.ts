import { describe, expect, it } from "vitest"
import { createDefaultIpoProfile, validateIpoProfile } from "./ipo-profile"
import { applyInputSettings, describeInputChannels } from "./ipo-input-settings"

describe("device-scoped input settings", () => {
  it("derives only compatible roles from the existing driver catalog", () => {
    const p = createDefaultIpoProfile()
    const c = describeInputChannels(p, "scd41")
    expect(c.find((x) => x.channel === "co2_ppm")?.compatibleRoles).toEqual([
      "inside.co2_ppm",
    ])
    expect(
      c.find((x) => x.channel === "temperature_c")?.compatibleRoles
    ).toEqual(["inside.temperature_c", "outside.temperature_c"])
    expect(
      c.find((x) => x.channel === "humidity_pct")?.compatibleRoles
    ).toEqual(["inside.humidity_pct", "outside.humidity_pct"])
  })
  it("edits temperature separately and keeps CO2 and RH bindings unchanged", () => {
    const p = createDefaultIpoProfile()
    const before = structuredClone(p)
    const result = applyInputSettings(p, "scd41", {
      label: "SCD41",
      enabled: true,
      assignments: [
        { channel: "temperature_c", role: "inside.temperature_c", priority: 1 },
      ],
    })
    expect(result.ok).toBe(true)
    if (!result.ok) throw Error(result.reason)
    expect(
      result.profile.signals.find((s) => s.role === "inside.temperature_c")
        ?.sources
    ).toEqual([
      { device_id: "tp357", channel: "temperature_c" },
      { device_id: "scd41", channel: "temperature_c" },
    ])
    expect(
      result.profile.signals.find((s) => s.role === "inside.co2_ppm")
    ).toEqual(before.signals.find((s) => s.role === "inside.co2_ppm"))
    expect(
      result.profile.signals.find((s) => s.role === "inside.humidity_pct")
    ).toEqual(before.signals.find((s) => s.role === "inside.humidity_pct"))
    expect(result.profile.links).toEqual(before.links)
    expect(validateIpoProfile(result.profile)).toEqual([])
    expect(p).toEqual(before)
  })
  it("disables and reenables without losing assignments", () => {
    const p = createDefaultIpoProfile()
    const off = applyInputSettings(p, "tp357", {
      label: "Indoor",
      enabled: false,
      assignments: [],
    })
    if (!off.ok) throw Error(off.reason)
    expect(off.profile.devices.find((d) => d.id === "tp357")?.enabled).toBe(
      false
    )
    expect(off.profile.signals).toEqual(p.signals)
    const on = applyInputSettings(off.profile, "tp357", {
      label: "Indoor",
      enabled: true,
      assignments: [],
    })
    if (!on.ok) throw Error(on.reason)
    expect(on.profile.signals).toEqual(p.signals)
  })
  it("supports unassignment and explicit reordering without touching other channels", () => {
    const p = createDefaultIpoProfile()
    const result = applyInputSettings(p, "tp357", {
      label: "Indoor",
      enabled: true,
      assignments: [{ channel: "temperature_c", role: null, priority: 0 }],
    })
    if (!result.ok) throw Error(result.reason)
    expect(
      result.profile.signals.find((s) => s.role === "inside.temperature_c")
        ?.sources
    ).toEqual([])
    expect(
      result.profile.signals.find((s) => s.role === "inside.humidity_pct")
        ?.sources
    ).toEqual([{ device_id: "tp357", channel: "humidity_pct" }])
  })
  it("fails atomically on incompatible roles, duplicate edits, bad priority or full target", () => {
    const p = createDefaultIpoProfile()
    const base = { label: "SCD41", enabled: true }
    expect(
      applyInputSettings(p, "scd41", {
        ...base,
        assignments: [
          { channel: "temperature_c", role: "inside.co2_ppm", priority: 0 },
        ],
      })
    ).toEqual({ ok: false, reason: "invalid_role" })
    expect(
      applyInputSettings(p, "scd41", {
        ...base,
        assignments: [
          { channel: "temperature_c", role: null, priority: 0 },
          { channel: "temperature_c", role: null, priority: 0 },
        ],
      })
    ).toEqual({ ok: false, reason: "invalid_channel" })
    expect(
      applyInputSettings(p, "scd41", {
        ...base,
        assignments: [{ channel: "temperature_c", role: null, priority: 4 }],
      })
    ).toEqual({ ok: false, reason: "invalid_priority" })
    const target = p.signals.find((s) => s.role === "inside.temperature_c")!
    target.sources.push(
      ...Array.from({ length: 3 }, (_, i) => ({
        device_id: "other_" + i,
        channel: "temperature_c",
      }))
    )
    const before = structuredClone(p)
    expect(
      applyInputSettings(p, "scd41", {
        ...base,
        assignments: [
          { channel: "co2_ppm", role: null, priority: 0 },
          {
            channel: "temperature_c",
            role: "inside.temperature_c",
            priority: 1,
          },
        ],
      })
    ).toEqual({ ok: false, reason: "capacity" })
    expect(p).toEqual(before)
  })
})

it("rejects air humidity as a soil moisture source despite identical units", () => {
  const profile = createDefaultIpoProfile()
  expect(
    applyInputSettings(profile, "tp357", {
      label: "Indoor",
      enabled: true,
      assignments: [
        {
          channel: "humidity_pct",
          role: "substrate.moisture_pct",
          priority: 0,
        },
      ],
    })
  ).toEqual({ ok: false, reason: "invalid_role" })
})
