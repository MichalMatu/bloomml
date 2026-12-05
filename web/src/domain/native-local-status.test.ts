import { describe, expect, it } from "vitest"
import { decodeLocalStatus } from "./native-local-status"

describe("local HTTP status", () => {
  it("uses the current device frame", () => {
    const rows = decodeLocalStatus({
      kind: "bloomml.native-status", schema_version: 1, generation: 1,
      cycle: { input: { measurements: {
        air_temperature_c: { status: "fresh", value: 24, age_ms: 0 },
        relative_humidity_pct: { status: "fresh", value: 55, age_ms: 0 },
        co2_ppm: { status: "fresh", value: 600, age_ms: 0 },
      } }, decision: null, io_status: "ok" },
      supervisor: { mode: "boot_locked", output_ready: false },
      outputs: null, health: { wifi: { state: "ip_ready" }, storage: null, profile: null },
    })
    expect(rows[0].rows.map(row => row.value)).toEqual(["24 °C", "55 %", "600 ppm"])
  })

  it("rejects unrelated or incomplete responses", () => {
    for (const value of [null, {}, { kind: "bloomml.native-status", schema_version: 1, generation: 1 }])
      expect(() => decodeLocalStatus(value)).toThrow()
  })
})
