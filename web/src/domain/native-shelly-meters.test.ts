import { describe, expect, it } from "vitest"
import {
  projectShellyMeters,
  unavailableShellyMeters,
} from "./native-shelly-meters"

const sample = {
  channel: 0,
  available: true,
  age_ms: 2000,
  output: false,
  power_w: 0,
  voltage_v: 245,
  current_a: 0,
  energy_wh: 151,
  temperature_c: null,
}
const frame = (channel = sample) => ({
  kind: "bloomml.shelly-meters",
  schema_version: 1,
  channels: [channel],
})
describe("local Shelly dashboard", () => {
  it("distinguishes real zero, OFF and missing measurement", () => {
    const rows = projectShellyMeters(frame())[0].rows
    expect(rows.find((r) => r.label === "Moc")?.value).toBe("0 W")
    expect(rows.find((r) => r.label === "Przekaźnik")?.value).toBe("OFF")
    expect(rows.find((r) => r.label === "Temperatura")?.value).toBe(
      "Niedostępne"
    )
  })
  it("displays the accumulated Wh counter in kWh without changing the input", () => {
    const energy = (energy_wh: number) =>
      projectShellyMeters(frame({ ...sample, energy_wh }))[0].rows.find(
        (row) => row.label === "Energia łącznie"
      )?.value
    expect(energy(30849.656)).toBe("30,85 kWh")
    expect(energy(151)).toBe("0,151 kWh")
    expect(energy(0)).toBe("0 kWh")
  })
  it("clears every value on disconnect or unavailable response", () => {
    const rows = projectShellyMeters(frame({ ...sample, available: false }))[0]
      .rows
    expect(rows.every((r) => r.value === "Niedostępne")).toBe(true)
    expect(
      unavailableShellyMeters(projectShellyMeters(frame()))[0].rows.every(
        (r) => r.value === "Niedostępne"
      )
    ).toBe(true)
  })
  it("rejects expired, malformed and misindexed fresh frames", () => {
    expect(() =>
      projectShellyMeters(frame({ ...sample, age_ms: 10000 }))
    ).toThrow()
    expect(() =>
      projectShellyMeters(frame({ ...sample, channel: 1 }))
    ).toThrow()
    expect(() =>
      projectShellyMeters(frame({ ...sample, voltage_v: NaN }))
    ).toThrow()
  })
  it("supports a controller with no configured meters", () => {
    expect(projectShellyMeters({ ...frame(), channels: [] })).toEqual([])
  })
})
