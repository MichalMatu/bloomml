import { describe, it, expect } from "vitest"
import {
  createDefaultIpoProfile,
  validateIpoControl,
  validateIpoProfile,
} from "./ipo-profile"
import {
  patchDraftTarget,
  patchOptionalCo2Target,
  targetSummary,
} from "./ipo-control-draft"

describe("processing draft target editor", () => {
  it("maps a blank or populated CO2 input atomically without changing the other period", () => {
    const control = createDefaultIpoProfile().control
    const enabled = patchOptionalCo2Target(control, "day", "850")
    expect(enabled.targets.day).toMatchObject({
      co2_enabled: true,
      co2_ppm: 850,
    })
    expect(enabled.targets.night).toBe(control.targets.night)
    expect(validateIpoControl(enabled)).toEqual([])
    const cleared = patchOptionalCo2Target(enabled, "day", "")
    expect(cleared.targets.day).toMatchObject({
      co2_enabled: false,
      co2_ppm: 0,
    })
    expect(validateIpoControl(cleared)).toEqual([])
    expect(
      validateIpoControl(patchOptionalCo2Target(control, "day", "0"))
    ).not.toEqual([])
  })
  it("uses the same validation for control edits and profile validation", () => {
    const profile = createDefaultIpoProfile()
    expect(validateIpoControl(profile.control)).toEqual([])
    const control = {
      ...profile.control,
      schedule: { day_start_hour: 8, night_start_hour: 8 },
    }
    expect(validateIpoControl(control).length).toBeGreaterThan(0)
    expect(validateIpoProfile({ ...profile, control })).toEqual(
      validateIpoControl(control)
    )
  })
  it("preserves the other period and inactive humidity setpoints when changing targets", () => {
    const control = createDefaultIpoProfile().control
    const next = patchDraftTarget(control, "day", "air_temperature_c", 24)
    expect(next.targets.day.air_temperature_c).toBe(24)
    expect(next.targets.day.relative_humidity_pct).toBe(
      control.targets.day.relative_humidity_pct
    )
    expect(next.targets.night).toBe(control.targets.night)
    expect(next.schedule).toBe(control.schedule)
  })
  it("keeps CO2 target toggles within the existing contract and never implies active dosing", () => {
    const control = createDefaultIpoProfile().control
    const enabled = patchDraftTarget(control, "day", "co2_enabled", true)
    expect(enabled.targets.day.co2_ppm).toBe(900)
    expect(validateIpoControl(enabled)).toEqual([])
    const disabled = patchDraftTarget(enabled, "day", "co2_enabled", false)
    expect(disabled.targets.day.co2_ppm).toBe(0)
    expect(targetSummary(disabled, "day").co2).toBe("CO₂ target off")
    expect(validateIpoControl(disabled)).toEqual([])
  })
})
