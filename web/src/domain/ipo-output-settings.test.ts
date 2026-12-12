import { describe, it, expect } from "vitest"
import { createDefaultIpoProfile, validateIpoProfile } from "./ipo-profile"
import { saveDraftOutput, draftOutputDevices } from "./ipo-output-settings"
import type { OutputSettings } from "./ipo-output-settings"

const settings: OutputSettings = {
  driver: "rf433.binary_socket",
  label: "Spare fan",
  locator: "socket:4",
  enabled: true,
  role: "exhaust_fan",
  minOn: 120,
  minOff: 120,
}
describe("atomic device and output mapping", () => {
  it("adds a physical device and its role in one draft transaction", () => {
    const p = createDefaultIpoProfile(),
      before = structuredClone(p)
    const result = saveDraftOutput(p, null, settings)
    expect(result.ok).toBe(true)
    if (!result.ok) throw Error(result.reason)
    expect(draftOutputDevices(result.profile).length).toBe(
      draftOutputDevices(p).length + 1
    )
    const device = result.profile.devices.find((d) => d.locator === "socket:4")!
    expect(
      result.profile.actuators.find((a) => a.device_id === device.id)
    ).toMatchObject({
      role: "exhaust_fan",
      min_on_ms: 120000,
      safe_state: "off",
    })
    expect(validateIpoProfile(result.profile)).toEqual([])
    expect(result.profile.links).toEqual(p.links)
    expect(p).toEqual(before)
  })
  it("rejects duplicate physical identity, invalid address and invalid times without mutation", () => {
    const p = createDefaultIpoProfile(),
      before = structuredClone(p)
    expect(
      saveDraftOutput(p, null, { ...settings, locator: "socket:1" })
    ).toEqual({ ok: false, reason: "duplicate_device" })
    expect(
      saveDraftOutput(p, null, { ...settings, locator: "invalid" })
    ).toEqual({ ok: false, reason: "invalid_device" })
    expect(saveDraftOutput(p, null, { ...settings, minOn: NaN })).toEqual({
      ok: false,
      reason: "invalid_times",
    })
    expect(p).toEqual(before)
  })
  it("preserves existing process links and ids, refuses incompatible role change", () => {
    const p = createDefaultIpoProfile()
    const device = p.devices.find((d) => d.id === "fan_socket")!
    const valid = saveDraftOutput(p, device.id, {
      ...settings,
      locator: device.locator,
      label: "Ventilation",
      enabled: false,
    })
    if (!valid.ok) throw Error(valid.reason)
    expect(valid.profile.links).toEqual(p.links)
    expect(
      valid.profile.actuators.find((a) => a.id === "exhaust")?.device_id
    ).toBe(device.id)
    expect(valid.profile.devices.find((d) => d.id === device.id)?.enabled).toBe(
      false
    )
    expect(
      saveDraftOutput(p, device.id, {
        ...settings,
        locator: device.locator,
        role: "light",
      })
    ).toEqual({ ok: false, reason: "linked_role" })
  })
  it("maps an existing unmapped output device without duplicating it", () => {
    const p = createDefaultIpoProfile()
    p.actuators = p.actuators.filter((a) => a.id !== "exhaust")
    p.links = p.links.filter((l) => l.actuator_id !== "exhaust")
    const next = saveDraftOutput(p, "fan_socket", {
      ...settings,
      locator: "socket:1",
    })
    if (!next.ok) throw Error(next.reason)
    expect(next.profile.devices.length).toBe(p.devices.length)
    expect(next.profile.actuators.length).toBe(p.actuators.length + 1)
    expect(validateIpoProfile(next.profile)).toEqual([])
  })
})
