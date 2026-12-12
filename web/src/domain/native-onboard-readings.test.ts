import { describe, it, expect } from "vitest"
import { projectOnboardReadings } from "./native-onboard-readings"
import type { NativeStatusEvidence } from "./native-status-view"

function sample(): NativeStatusEvidence {
  return {
    cycle: {
      input: {
        measurements: {
          air_temperature_c: { status: "fresh", value: 27.5, age_ms: 10 },
          relative_humidity_pct: { status: "fresh", value: 50, age_ms: 10 },
          co2_ppm: { status: "fresh", value: 1103, age_ms: 2500 },
        },
      },
      decision: null,
      io_status: "ok",
    },
    health: {
      wifi: { state: "ip_ready" },
      storage: null,
      profile: {
        active_origin: "builtin_mint",
        active_generation: 0,
        stored_generation: null,
      },
    },
    supervisor: { mode: "boot_locked", output_ready: false },
    outputs: null,
    local_clock: {
      valid: true,
      unix_time_s: Date.UTC(2026, 11, 10, 18, 1, 11) / 1000,
      last_ntp_sync_unix_s: Date.UTC(2026, 11, 10, 17, 0, 0) / 1000,
    },
  }
}
describe("onboard input card evidence", () => {
  it("uses only actual CO2 and RTC values", () => {
    const result = projectOnboardReadings(sample())
    expect(result.co2).toEqual({
      main: "1103 ppm",
      secondary: "CO₂",
      metaLeft: "",
      metaRight: "Last valid 2s ago",
    })
    expect(result.clock.main).toBe("19:01:11")
    expect(result.clock.metaLeft).toBe("NTP 18:00:00")
    expect(result.clock.metaRight).toBe("Valid")
    expect(JSON.stringify(result)).not.toContain("27.5")
  })
  it("never relabels stale, invalid, missing, or unqualified semantic measurements as fresh hardware readings", () => {
    const p = sample()
    const co2 = p.cycle.input!.measurements.co2_ppm
    co2.status = "stale"
    expect(projectOnboardReadings(p).co2.main).toBe("—")
    expect(projectOnboardReadings(p).co2.metaLeft).toBe("Stale")
    co2.status = "invalid"
    co2.value = null
    expect(projectOnboardReadings(p).co2.metaRight).toBe("Last valid —")
    p.local_clock = {
      valid: false,
      unix_time_s: null,
      last_ntp_sync_unix_s: null,
    }
    expect(projectOnboardReadings(p).clock.main).toBe("—")
    expect(projectOnboardReadings(p).clock.metaRight).toBe("Invalid")
    p.health.profile!.active_origin = "operator_v2"
    co2.status = "fresh"
    co2.value = 1200
    expect(projectOnboardReadings(p).co2.main).toBe("—")
    expect(projectOnboardReadings(null).co2.main).toBe("—")
    expect(projectOnboardReadings(null).clock.main).toBe("—")
  })
})
