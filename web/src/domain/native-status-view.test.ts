import { describe, expect, it } from "vitest"
import { projectDeviceSections, projectNativeStatus } from "./native-status-view"
import type { NativeStatusEvidence } from "./native-status-view"

function sample(): NativeStatusEvidence {
  return {
    cycle: {
      input: { measurements: {
        air_temperature_c: { status: "fresh", value: 0, age_ms: 0 },
        relative_humidity_pct: { status: "stale", value: 50, age_ms: 31000 },
        co2_ppm: { status: "invalid", value: null, age_ms: 1 },
      } },
      decision: { mode: "ml_shadow", authoritative_ml: false, runtime_status: "ok" },
      io_status: "ok",
    },
    supervisor: { mode: "boot_locked", output_ready: false },
    outputs: { endpoints: [{
      endpoint_id: 1,
      requested: { level: 1, source: "climate" },
      resolved: "off",
      attempt: { command: { state: "off" }, status: "failed", error: "io_failure" },
      last_successful_command: { state: "on", provenance: "restored" },
      physical_observation: { state: "on", independent: false },
    }] },
    health: {
      wifi: { state: "ip_ready" },
      storage: { backend: "sd", sd_mounted: true, write_errors: 1, queue_drops: 2 },
      profile: { active_origin: "builtin_mint", active_generation: 0, stored_generation: 4 },
    },
  }
}

describe("offline native-status presentation", () => {
  it("uses only actual meter and output evidence in the local device inventory", () => {
    const meter = { title: "Shelly 1", rows: [{ label: "Moc", value: "0 W" }] }
    const devices = projectDeviceSections(projectNativeStatus(sample()), [meter])
    expect(devices.map(s => s.title)).toEqual(["Shelly 1", "Wyjście 1"])
    expect(devices[1].rows.at(-1)?.value).toBe("Niedostępne")
    const offline = projectDeviceSections(projectNativeStatus(null), [])
    expect(offline.map(s => s.title)).toEqual(["Wyjścia"])
    expect(offline.flatMap(s => s.rows).every(r => r.value === "Niedostępne")).toBe(true)
  })
  it("uses unavailable rather than synthetic zero on missing evidence", () => {
    const sections = projectNativeStatus(null)
    expect(sections.flatMap(s => s.rows).every(r => r.value === "Niedostępne")).toBe(true)
  })

  it("separates stale, invalid and actual zero measurements", () => {
    const sections = projectNativeStatus(sample())
    expect(sections[0].rows.map(r => r.value)).toEqual(["0 °C", "50 % · nieaktualny", "Nieprawidłowy"])
    expect(sections[1].rows[1].value).toBe("Rule · ok")
  })

  it("never promotes command history or non-independent readback into physical evidence", () => {
    const evidence = sample()
    const rows = projectNativeStatus(evidence)[2].rows
    expect(rows.map(r => r.value)).toEqual([
      "100% · climate", "OFF", "OFF · failed · io_failure",
      "ON · odtworzona", "Niedostępne",
    ])
    evidence.outputs!.endpoints[0].physical_observation!.independent = true
    expect(projectNativeStatus(evidence)[2].rows[4].value).toBe("ON · niezależny")
  })

  it("retains stored and active generations separately and clears on unavailable frame", () => {
    const evidence = sample()
    expect(projectNativeStatus(evidence).at(-1)?.rows[2].value).toContain("aktywny: 0 · zapisany: 4")
    evidence.cycle.input = null
    evidence.cycle.decision = null
    expect(projectNativeStatus(evidence)[0].rows.every(r => r.value === "Niedostępne")).toBe(true)
    expect(projectNativeStatus(null).flatMap(s => s.rows).every(r => r.value === "Niedostępne")).toBe(true)
  })
})
