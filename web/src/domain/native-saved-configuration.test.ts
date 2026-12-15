import { describe, expect, it } from "vitest"
import { decodeSavedConfiguration } from "./native-saved-configuration"

// Neutral V3 record with a TP357, two inputs and an RF433 exhaust relay.
const record = () =>
  Uint8Array.from(
    "49504f320300070000000202010000010006160030750000000000000000c441000068420000a03f0000ac41000082420000603f01000061440000000000010001010a000001000000010b00070100000001000a000000010a0001000c000b00060001c0d40100c0d40100b0753b60"
      .match(/../g)!
      .map((byte) => Number.parseInt(byte, 16))
  )

describe("configuration read from the ESP journal", () => {
  it("restores device assignments, targets and output constraints", () => {
    const saved = decodeSavedConfiguration(record().buffer)
    expect(saved.generation).toBe(7)
    expect(saved.profile.devices.map((device) => device.locator)).toEqual([
      "runtime:tp357",
      "socket:1",
    ])
    expect(saved.profile.actuators[0]).toMatchObject({
      role: "exhaust_fan",
      min_on_ms: 120000,
      min_off_ms: 120000,
    })
    expect(saved.profile.signals[0].sources[0]).toEqual({
      device_id: "device_10",
      channel: "temperature_c",
    })
    expect(saved.profile.control.targets.day).toMatchObject({
      co2_enabled: true,
      co2_ppm: 900,
      air_vpd_kpa: 1.25,
    })
    expect(saved.profile.links).toHaveLength(3)
  })

  it("distinguishes an empty journal from an invalid record", () => {
    expect(decodeSavedConfiguration(new ArrayBuffer(0)).generation).toBe(0)
    const damaged = record()
    damaged[10] ^= 1
    expect(() => decodeSavedConfiguration(damaged.buffer)).toThrow()
    expect(() =>
      decodeSavedConfiguration(damaged.slice(0, -1).buffer)
    ).toThrow()
  })
})
