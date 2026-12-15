import { describe, expect, it } from "vitest"
import { createDefaultIpoProfile, validateIpoProfile } from "./ipo-profile"
import {
  assignSensor,
  availableRuntimeBleInputs,
  decodeBleSensors,
  observedSensor,
  sensorAssignment,
  sensorLocator,
  sensorName,
} from "./native-ble-sensors"

const packet = {
  mac: "12:34:56:78:AB:CD",
  kind: "tp357",
  accepted: 3,
  last_valid_age_ms: 200,
  temperature_c: 0,
  humidity_pct: 52,
}
const frame = (devices: unknown[]) => ({ schema_version: 1, devices })
describe("BLE draft sensor cards", () => {
  it("offers only unconfigured runtime sources without pretending to pin a discovered MAC", () => {
    const empty = emptyNativeInputDraft(createDefaultIpoProfile())
    const discovered = decodeBleSensors(
      frame([packet, { ...packet, mac: "12:34:56:78:AB:CE" }])
    )
    expect(
      availableRuntimeBleInputs(empty, discovered).map((d) => d.locator)
    ).toEqual(["runtime:tp357"])
    expect(
      availableRuntimeBleInputs(createDefaultIpoProfile(), discovered)
    ).toEqual([])
    expect(availableRuntimeBleInputs(empty, [])).toEqual([])
  })
  it("uses the full device identity and never guesses a MAC from a runtime alias", () => {
    const [sensor] = decodeBleSensors(frame([packet]))
    expect(sensorName(sensor)).toBe("TP357-ABCD")
    expect(sensor.temperature).toBe(0)
    const p = createDefaultIpoProfile()
    const d = p.devices[0]
    expect(observedSensor(d, [sensor])).toBeUndefined()
    expect(
      observedSensor({ ...d, locator: sensorLocator(sensor) }, [sensor])
    ).toEqual(sensor)
    expect(
      observedSensor({ ...d, locator: "ble:00:00:00:00:AB:CD" }, [sensor])
    ).toBeUndefined()
  })
  it("rejects ambiguous or malformed identities and measurements; ignores no valid reading", () => {
    expect(() => decodeBleSensors(frame([packet, packet]))).toThrow()
    expect(() =>
      decodeBleSensors(frame([{ ...packet, mac: "ABCD" }]))
    ).toThrow()
    expect(() =>
      decodeBleSensors(frame([{ ...packet, humidity_pct: 101 }]))
    ).toThrow()
    expect(decodeBleSensors(frame([{ ...packet, accepted: 0 }]))).toEqual([])
  })
  it("moves a climate pair together without evicting other sources or touching other graph areas", () => {
    const original = createDefaultIpoProfile()
    const copy = structuredClone(original)
    const next = assignSensor(original, "xiaomi", "inside", 1)!
    expect(sensorAssignment(next, "xiaomi")).toEqual({
      role: "inside",
      priority: 1,
    })
    expect(sensorAssignment(next, "tp357")).toEqual({
      role: "inside",
      priority: 0,
    })
    expect(next.actuators).toEqual(copy.actuators)
    expect(next.control).toEqual(copy.control)
    expect(next.signals.find((s) => s.role === "inside.co2_ppm")).toEqual(
      copy.signals.find((s) => s.role === "inside.co2_ppm")
    )
    expect(validateIpoProfile(next)).toEqual([])
    expect(original).toEqual(copy)
    const detached = assignSensor(next, "xiaomi", "none", 0)!
    expect(sensorAssignment(detached, "xiaomi").role).toBe("none")
  })
  it("does not evict an existing source when the four source slots are full", () => {
    const profile = createDefaultIpoProfile()
    const t = profile.signals.find((s) => s.role === "inside.temperature_c")!
    t.sources.push(
      ...Array.from({ length: 3 }, (_, i) => ({
        device_id: "other_" + i,
        channel: "temperature_c",
      }))
    )
    expect(assignSensor(profile, "xiaomi", "inside", 0)).toBeNull()
  })
})

import {
  BOARD_INPUTS,
  emptyNativeInputDraft,
  isPhysicalBleInput,
  isBoardInput,
  addBoardInput,
  assignBoardInput,
} from "./native-ble-sensors"

describe("native Input inventory", () => {
  it("does not display example aliases or select onboard devices automatically", () => {
    const original = createDefaultIpoProfile()
    const empty = emptyNativeInputDraft(original)
    expect(empty.profile_id).toBe("controller")
    expect(
      empty.devices.filter((d) => isPhysicalBleInput(d) || isBoardInput(d))
    ).toEqual([])
    expect(empty.devices).toEqual([])
    expect(empty.actuators).toEqual([])
    expect(empty.signals.every((s) => s.sources.length === 0)).toBe(true)
    expect(empty.links).toEqual([])
    expect(empty.control).toEqual(original.control)
    expect(empty.processes).toEqual(
      original.processes.map((p) =>
        p.kind === "light_schedule" ? { ...p, enabled: false } : p
      )
    )
    expect(validateIpoProfile(empty)).toContain(
      "devices: at least one device required"
    )
    expect(validateIpoProfile(empty, { allowEmptyDevices: true })).toEqual([])
    expect(original.devices.length).toBe(7)
  })
  it("adds each onboard device only once and explicitly assigns its supported role", () => {
    const empty = emptyNativeInputDraft(createDefaultIpoProfile())
    const scd = addBoardInput(empty, BOARD_INPUTS[0])
    expect(addBoardInput(scd, BOARD_INPUTS[0])).toBe(scd)
    expect(isBoardInput(scd.devices.at(-1)!)).toBe(true)
    expect(
      scd.signals.find((s) => s.role === "inside.co2_ppm")?.sources
    ).toEqual([])
    const assigned = assignBoardInput(scd, "scd41", true)
    expect(
      assigned.signals.find((s) => s.role === "inside.co2_ppm")?.sources
    ).toEqual([{ device_id: "scd41", channel: "co2_ppm" }])
    expect(
      assignBoardInput(assigned, "scd41", false).signals.find(
        (s) => s.role === "inside.co2_ppm"
      )?.sources
    ).toEqual([])
    const rtc = addBoardInput(assigned, BOARD_INPUTS[1])
    expect(
      assignBoardInput(rtc, "rtc", true).signals.find(
        (s) => s.role === "clock.time"
      )?.sources
    ).toEqual([{ device_id: "rtc", channel: "unix_time" }])
  })
})

describe("BLE sensor metadata", () => {
  it("uses only reported battery and signal strength, including a real zero battery", () => {
    const [observed] = decodeBleSensors(
      frame([{ ...packet, reported_battery_pct: 0, rssi_dbm: -62 }])
    )
    expect(observed.battery).toBe(0)
    expect(observed.rssi).toBe(-62)
    const [missing] = decodeBleSensors(
      frame([{ ...packet, reported_battery_pct: null, rssi_dbm: null }])
    )
    expect(missing.battery).toBeNull()
    expect(missing.rssi).toBeNull()
    const [invalid] = decodeBleSensors(
      frame([{ ...packet, reported_battery_pct: 101, rssi_dbm: 5 }])
    )
    expect(invalid.battery).toBeNull()
    expect(invalid.rssi).toBeNull()
  })
})
