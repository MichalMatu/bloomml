import { describe, expect, it } from "vitest"
import { formatShellyProbe, parseShellyStatus } from "./socket-console"

describe("read-only Shelly console contract", () => {
  it("encodes explicit private address and channel", () => {
    expect(formatShellyProbe("192.168.10.20", "02:02:03:04:05:06", 4, 3)).toBe(
      "C0A80A14 020203040506 4 3"
    )
    for (const ip of [
      "8.8.8.8",
      "192.168.10.255",
      "192.168.10.0",
      "192.168.010.20",
      "10.0.0.256",
    ])
      expect(() => formatShellyProbe(ip, "020203040506", 4, 3)).toThrow()
    expect(() => formatShellyProbe("10.0.0.1", "010203040506", 4, 3)).toThrow()
    expect(() => formatShellyProbe("10.0.0.1", "020203040506", 3, 1)).toThrow()
  })
  it("distinguishes fresh relay readback and unavailable evidence", () => {
    expect(
      parseShellyStatus(
        "shelly state=completed available=1 relay=on power_available=1 power_w=2.500"
      )
    ).toEqual({ state: "completed", available: true, relay: "on", power: 2.5 })
    expect(
      parseShellyStatus(
        "shelly state=expired available=0 relay=unknown power_available=0 power_w=0.000"
      ).power
    ).toBeNull()
    expect(() =>
      parseShellyStatus(
        "shelly state=expired available=1 relay=on power_available=1 power_w=2.500"
      )
    ).toThrow()
    expect(() =>
      parseShellyStatus(
        "shelly state=completed available=1 relay=on power_available=1 power_w=nan"
      )
    ).toThrow()
  })
})
