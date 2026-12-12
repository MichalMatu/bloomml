import { describe, it, expect } from "vitest"
import {
  createDefaultIpoProfile,
  validateIpoControl,
  validateIpoProfile,
} from "./ipo-profile"
import { patchDraftTarget, targetSummary } from "./ipo-control-draft"

describe("processing draft target editor", () => {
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
