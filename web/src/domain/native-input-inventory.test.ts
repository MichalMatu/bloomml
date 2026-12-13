import { describe, it, expect } from "vitest"
import { createDefaultIpoProfile, createIpoDevice } from "./ipo-profile"
import { draftInputDevices, applyInputSettings } from "./ipo-input-settings"
import {
  boardAssignment,
  assignBoardInput,
  emptyNativeInputDraft,
} from "./native-ble-sensors"

describe("native input inventory and quick assignment truth", () => {
  it("preserves imported runtime aliases and supported draft-only input drivers", () => {
    const profile = createDefaultIpoProfile()
    profile.devices.push(createIpoDevice("extra_sensor", "i2c.bme280"))
    expect(draftInputDevices(profile).map((d) => d.id)).toEqual(
      expect.arrayContaining([
        "tp357",
        "xiaomi",
        "rtc",
        "scd41",
        "extra_sensor",
      ])
    )
    expect(draftInputDevices(profile).some((d) => d.id === "fan_socket")).toBe(
      false
    )
    const before = structuredClone(profile)
    expect(draftInputDevices(emptyNativeInputDraft(profile))).toEqual([])
    expect(profile).toEqual(before)
    expect(
      draftInputDevices(profile).some((d) => d.id === "extra_sensor")
    ).toBe(true)
  })
  it("marks independent SCD41 temperature/humidity assignments as custom and never changes them through quick controls", () => {
    const profile = createDefaultIpoProfile()
    expect(boardAssignment(profile, "scd41")).toEqual({
      role: "assigned",
      priority: 0,
    })
    const result = applyInputSettings(profile, "scd41", {
      label: "SCD41",
      enabled: true,
      assignments: [
        { channel: "temperature_c", role: "inside.temperature_c", priority: 1 },
      ],
    })
    if (!result.ok) throw Error(result.reason)
    expect(boardAssignment(result.profile, "scd41")).toEqual({
      role: "custom",
      priority: -1,
    })
    expect(assignBoardInput(result.profile, "scd41", false)).toBe(
      result.profile
    )
    const single = applyInputSettings(result.profile, "scd41", {
      label: "SCD41",
      enabled: true,
      assignments: [{ channel: "co2_ppm", role: null, priority: 0 }],
    })
    if (!single.ok) throw Error(single.reason)
    expect(boardAssignment(single.profile, "scd41").role).toBe("custom")
    expect(assignBoardInput(single.profile, "scd41", true)).toBe(single.profile)
  })
  it("does not mutate disabled board bindings", () => {
    const profile = createDefaultIpoProfile()
    const result = applyInputSettings(profile, "scd41", {
      label: "SCD41",
      enabled: false,
      assignments: [],
    })
    if (!result.ok) throw Error(result.reason)
    expect(assignBoardInput(result.profile, "scd41", false)).toBe(
      result.profile
    )
  })
})
