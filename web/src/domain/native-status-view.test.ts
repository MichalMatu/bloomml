import { describe, expect, it } from "vitest"
import {
  airVpd,
  matchRfOutputSection,
  projectDeviceSections,
  projectNativeStatus,
} from "./native-status-view"
import type { NativeStatusEvidence } from "./native-status-view"
import { assertNativeStatusEvidence } from "./native-status-evidence"

function sample(): NativeStatusEvidence {
  return {
    cycle: {
      input: {
        measurements: {
          air_temperature_c: { status: "fresh", value: 0, age_ms: 0 },
          relative_humidity_pct: { status: "stale", value: 50, age_ms: 31000 },
          co2_ppm: { status: "invalid", value: null, age_ms: 1 },
        },
      },
      decision: {
        mode: "ml_shadow",
        authoritative_ml: false,
        runtime_status: "ok",
      },
      io_status: "ok",
    },
    supervisor: { mode: "boot_locked", output_ready: false },
    outputs: {
      endpoints: [
        {
          endpoint_id: 1,
          requested: { level: 1, source: "climate" },
          resolved: "off",
          attempt: {
            command: { state: "off" },
            status: "failed",
            error: "io_failure",
          },
          last_successful_command: { state: "on", provenance: "restored" },
          physical_observation: { state: "on", independent: false },
        },
      ],
    },
    health: {
      wifi: { state: "ip_ready" },
      storage: {
        backend: "sd",
        sd_mounted: true,
        write_errors: 1,
        queue_drops: 2,
      },
      profile: {
        active_origin: "builtin_mint",
        active_generation: 0,
        stored_generation: 4,
      },
    },
  }
}

describe("offline native-status presentation", () => {
  it("binds controller evidence only to the exact preset, role and dwell", () => {
    const evidence = sample()
    const endpoint = evidence.outputs!.endpoints[0]
    endpoint.rf_binding = {slot: 1, role: "exhaust_fan", min_on_ms: 30000, min_off_ms: 30000}
    endpoint.owner_mode = {mode: "locked", manual_requested: null}
    assertNativeStatusEvidence(evidence)
    const sections = projectNativeStatus(evidence)
    const device = {driver: "rf433.binary_socket", locator: "socket:1", enabled: true}
    const mapping = {role: "exhaust_fan", min_on_ms: 30000, min_off_ms: 30000}
    const matched = matchRfOutputSection(sections, device, [mapping])
    expect(matched?.rows.find(r => r.label === "Control mode")?.value).toBe("LOCKED")
    expect(matchRfOutputSection(sections, {...device, locator: "socket:2"}, [mapping])).toBeUndefined()
    expect(matchRfOutputSection(sections, device, [{...mapping, role: "light"}])).toBeUndefined()
    expect(matchRfOutputSection(sections, device, [{...mapping, min_off_ms: 1}])).toBeUndefined()
    expect(matchRfOutputSection(sections, {...device, enabled: false}, [mapping])).toBeUndefined()
    expect(matchRfOutputSection(sections, device, [mapping, mapping])).toBeUndefined()
    expect(matchRfOutputSection([...sections, matched!], device, [mapping])).toBeUndefined()
    expect(matchRfOutputSection(projectNativeStatus(null), device, [mapping])).toBeUndefined()
    expect(matched?.rows.find(r => r.label === "Physical readback")?.value).toBe("Unavailable")
    endpoint.rf_binding.slot = 4 as 1
    expect(() => assertNativeStatusEvidence(evidence)).toThrow()
  })
  it("uses only actual meter and output evidence in the local device inventory", () => {
    const meter = {
      title: "Shelly 1",
      rows: [{ label: "Power", value: "0 W" }],
    }
    const devices = projectDeviceSections(projectNativeStatus(sample()), [
      meter,
    ])
    expect(devices.map((s) => s.title)).toEqual(["Shelly 1", "Output 1"])
    expect(devices[1].rows.at(-1)?.value).toBe("Unavailable")
    const offline = projectDeviceSections(projectNativeStatus(null), [])
    expect(offline.map((s) => s.title)).toEqual(["Outputs"])
    expect(
      offline.flatMap((s) => s.rows).every((r) => r.value === "Unavailable")
    ).toBe(true)
  })
  it("uses unavailable rather than synthetic zero on missing evidence", () => {
    const sections = projectNativeStatus(null)
    expect(
      sections.flatMap((s) => s.rows).every((r) => r.value === "Unavailable")
    ).toBe(true)
  })

  it("separates stale, invalid and actual zero measurements", () => {
    const sections = projectNativeStatus(sample())
    expect(sections[0].rows.map((r) => r.value)).toEqual([
      "0 °C",
      "50 % · stale",
      "Invalid",
      "Unavailable",
    ])
    expect(sections[1].rows[1].value).toBe("Rule · ok")
  })

  it("compares only actual safe proposals and never treats Shadow as execution", () => {
    const evidence = sample()
    const decision = evidence.cycle.decision!
    decision.rule_safe = { exhaust_fan: 0, humidifier: 1 }
    decision.ml_safe = { exhaust_fan: 0.42, humidifier: 0.5 }
    const process = () => projectNativeStatus(evidence)[1].rows
    const value = (label: string) =>
      process().find((r) => r.label === label)?.value
    expect(value("ML Shadow")).toBe("Observation · no control")
    expect(value("Exhaust (Rule / Shadow)")).toBe("0% / 42%")
    expect(value("Humidification (Rule / Shadow)")).toBe("100% / 50%")
    expect(value("Heating (Rule / Shadow)")).toBe("Unavailable")
    decision.ml_safe.exhaust_fan = NaN
    expect(value("Exhaust (Rule / Shadow)")).toBe("0% / Unavailable")
    decision.runtime_status = "ml_inference_failed"
    expect(value("Humidification (Rule / Shadow)")).toBe("100% / Unavailable")
    decision.runtime_status = "ok"
    decision.mode = "rule"
    expect(value("ML Shadow")).toBe("Inactive")
    expect(value("Humidification (Rule / Shadow)")).toBe("100% / Unavailable")
    decision.mode = "ml_shadow"
    decision.ml_safe = null
    expect(value("ML Shadow")).toBe("Unavailable")
    evidence.cycle.decision = null
    expect(value("Humidification (Rule / Shadow)")).toBe("Unavailable")
  })

  it("never promotes command history or non-independent readback into physical evidence", () => {
    const evidence = sample()
    const rows = projectNativeStatus(evidence)[2].rows
    expect(rows.map((r) => r.value)).toEqual([
      "100% · climate",
      "OFF",
      "OFF · failed · io_failure",
      "ON · restored",
      "Unavailable",
    ])
    evidence.outputs!.endpoints[0].physical_observation!.independent = true
    expect(projectNativeStatus(evidence)[2].rows[4].value).toBe(
      "ON · independent"
    )
  })

  it("shows only observed RTC time and historical NTP sync in Warsaw time", () => {
    const evidence = sample()
    const value = (
      label: string,
      input: NativeStatusEvidence | null = evidence
    ) =>
      projectNativeStatus(input)
        .at(-1)
        ?.rows.find((r) => r.label === label)?.value
    const rtc = "RTC clock"
    const ntp = "Last NTP sync (since boot)"
    expect(value(rtc)).toBe("Unavailable")
    expect(value(ntp)).toBe("Unavailable")
    const utc = Date.UTC(2026, 11, 6, 20, 0, 0) / 1000
    evidence.local_clock = {
      valid: true,
      unix_time_s: utc,
      last_ntp_sync_unix_s: utc - 60,
    }
    expect(value(rtc)).toContain("21:00:00 · Warsaw")
    expect(value(ntp)).toContain("20:59:00 · Warsaw")
    evidence.local_clock.valid = false
    evidence.local_clock.unix_time_s = null
    expect(value(rtc)).toBe("Invalid")
    expect(value(ntp)).toContain("20:59:00 · Warsaw")
    evidence.local_clock.valid = true
    evidence.local_clock.unix_time_s = NaN
    evidence.local_clock.last_ntp_sync_unix_s = 0
    expect(value(rtc)).toBe("Unavailable")
    expect(value(ntp)).toBe("Unavailable")
    expect(value(rtc, null)).toBe("Unavailable")
    expect(value(ntp, null)).toBe("Unavailable")
  })

  it("retains stored and active generations separately and clears on unavailable frame", () => {
    const evidence = sample()
    expect(projectNativeStatus(evidence).at(-1)?.rows[2].value).toContain(
      "active: 0 · stored: 4"
    )
    evidence.cycle.input = null
    evidence.cycle.decision = null
    expect(
      projectNativeStatus(evidence)[0].rows.every(
        (r) => r.value === "Unavailable"
      )
    ).toBe(true)
    expect(
      projectNativeStatus(null)
        .flatMap((s) => s.rows)
        .every((r) => r.value === "Unavailable")
    ).toBe(true)
  })
})

describe("air VPD presentation", () => {
  it("uses only fresh in-range temperature and humidity", () => {
    const t = { status: "fresh" as const, value: 25, age_ms: 0 }
    const rh = { status: "fresh" as const, value: 60, age_ms: 0 }
    expect(airVpd(t, rh)).toBeCloseTo(1.267, 2)
    expect(airVpd(t, { ...rh, value: 100 })).toBe(0)
    expect(airVpd(t, { ...rh, status: "stale" })).toBeNull()
    expect(airVpd(t, { ...rh, value: 101 })).toBeNull()
    expect(airVpd({ ...t, value: NaN }, rh)).toBeNull()
    expect(airVpd(undefined, rh)).toBeNull()
  })
})

describe("admitted current control context", () => {
  it("uses active targets, actual capabilities, per-goal diagnostics and recorded write time", () => {
    const e = sample()
    e.cycle.input!.humidity_mode = "vpd"
    e.cycle.input!.targets = {
      air_temperature_c: 25,
      relative_humidity_pct: 60,
      air_vpd_kpa: 1.2,
      co2_enabled: false,
      co2_ppm: 0,
    }
    e.cycle.input!.capabilities = {
      heater: false,
      cooler: false,
      exhaust_fan: true,
      humidifier: false,
      dehumidifier: false,
      co2_doser: false,
    }
    e.cycle.decision!.rule_goals = {
      unmet: 1,
      measurement_unusable: 0,
      target_invalid: 0,
      no_equipment: 1,
      no_usable_route: 0,
      constrained: 0,
      conditional_ventilation: 0,
      disabled: 4,
      ventilation_uncertain: 0,
    }
    e.cycle.decision!.safety_interventions = 1 << 8
    e.health.storage!.captured_ms = 15000
    e.health.storage!.last_write_ms = 12000
    const rows = projectNativeStatus(e)[1].rows
    const value = (label: string) => rows.find((r) => r.label === label)?.value
    expect(value("Active temperature goal")).toBe("25 °C")
    expect(value("Active humidity goal")).toBe("1.2 kPa")
    expect(value("Active CO₂ goal")).toBeUndefined()
    expect(value("Controller capabilities")).toBe("Exhaust")
    expect(value("Temperature · Rule")).toBe("Goal unmet · No equipment")
    expect(value("CO₂ · Rule")).toBeUndefined()
    expect(value("Safety interventions")).toBe("Required sensor unusable")
    expect(
      projectNativeStatus(e)
        .at(-1)
        ?.rows.find((r) => r.label === "Logger")?.value
    ).toBe("SD · last write 3 s before snapshot")
    expect(
      projectNativeStatus(null)[1].rows.some((r) =>
        r.label.startsWith("Active ")
      )
    ).toBe(false)
  })
})
