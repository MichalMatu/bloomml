import { describe, expect, it } from "vitest"
import {
  projectShellyMeters,
  expireShellyMeters,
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
    expect(rows.find((r) => r.label === "Power")?.value).toBe("0 W")
    expect(rows.find((r) => r.label === "Relay")?.value).toBe("OFF")
    expect(rows.find((r) => r.label === "Temperature")?.value).toBe(
      "Unavailable"
    )
  })
  it("displays the accumulated Wh counter in kWh without changing the input", () => {
    const energy = (energy_wh: number) =>
      projectShellyMeters(frame({ ...sample, energy_wh }))[0].rows.find(
        (row) => row.label === "Total energy"
      )?.value
    expect(energy(30849.656)).toBe("30.85 kWh")
    expect(energy(151)).toBe("0.151 kWh")
    expect(energy(0)).toBe("0 kWh")
  })
  it("clears every value on disconnect or unavailable response", () => {
    const rows = projectShellyMeters(frame({ ...sample, available: false }))[0]
      .rows
    expect(rows.every((r) => r.value === "Unavailable")).toBe(true)
    expect(
      unavailableShellyMeters(projectShellyMeters(frame()))[0].rows.every(
        (r) => r.value === "Unavailable"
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
  it("associates only exact fresh explicitly bound readings", () => {
    const locator = "shelly:192.168.1.20:0"
    const bound = projectShellyMeters(
      frame({ ...sample, locator } as typeof sample)
    )[0]
    expect(bound.shellyLocator).toBe(locator)
    expect(unavailableShellyMeters([bound])[0].shellyLocator).toBeUndefined()
    expect(projectShellyMeters(frame())[0].shellyLocator).toBeUndefined()
    expect(() =>
      projectShellyMeters(
        frame({ ...sample, locator, available: false } as typeof sample)
      )
    ).toThrow()
    expect(() =>
      projectShellyMeters(
        frame({ ...sample, locator: "shelly:8.8.8.8:0" } as typeof sample)
      )
    ).toThrow()
  })
  it("expires each physical observation independently at its remaining freshness deadline", () => {
    const first = { ...sample, locator: "shelly:192.168.1.20:0", age_ms: 9000 }
    const second = { ...sample, channel: 1, locator: "shelly:192.168.1.21:0" }
    const rows = projectShellyMeters(
      { ...frame(), channels: [first, second] },
      100
    )
    expect(expireShellyMeters(rows, 1099)).toEqual(rows)
    const expired = expireShellyMeters(rows, 1100)
    expect(expired[0].shellyLocator).toBeUndefined()
    expect(expired[0].meterValidUntil).toBeUndefined()
    expect(expired[0].rows.every((row) => row.value === "Unavailable")).toBe(true)
    expect(expired[1]).toBe(rows[1])
    expect(rows[0].rows.find((row) => row.label === "Relay")?.value).toBe("OFF")
    expect(expireShellyMeters(expired, 8100).every(
      (section) => section.rows.every((row) => row.value === "Unavailable")
    )).toBe(true)
  })
  it("supports a controller with no configured meters", () => {
    expect(projectShellyMeters({ ...frame(), channels: [] })).toEqual([])
  })
})
