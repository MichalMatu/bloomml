import { describe, it, expect } from "vitest"
import {
  encodeRfAddress,
  parseRfAddress,
  encodeShellyAddress,
  parseShellyAddress,
  rfAddressesOverlap,
} from "./native-output-address"
import {
  createDefaultIpoProfile,
  validateIpoProfile,
  parseIpoJson,
} from "./ipo-profile"
import { emptyNativeInputDraft } from "./native-ble-sensors"
import { saveDraftOutput, saveNativeDraftOutput } from "./ipo-output-settings"
import type { OutputSettings } from "./ipo-output-settings"
import { assessCrowPanelProfile } from "./ipo-board-readiness"

const frame = {
  on: "12345",
  off: "54321",
  bits: "16",
  protocol: "2",
  pulseUs: "560",
  repeat: "10",
}
const settings: OutputSettings = {
  driver: "rf433.binary_socket",
  label: "Custom",
  locator: encodeRfAddress(frame),
  enabled: true,
  role: "heater",
  minOn: 0,
  minOff: 0,
}
describe("explicit output draft addresses", () => {
  it("roundtrips bounded canonical RF fields", () => {
    expect(parseRfAddress(settings.locator)).toEqual(frame)
    for (const patch of [
      { on: "0" },
      { off: frame.on },
      { bits: "8" },
      { protocol: "13" },
      { repeat: "51" },
      { pulseUs: "39" },
      { on: "01" },
    ])
      expect(encodeRfAddress({ ...frame, ...patch })).toBe("")
    expect(parseRfAddress(settings.locator + ":1")).toBeUndefined()
  })
  it("detects RF command collisions even across fixed and custom locators", () => {
    expect(
      rfAddressesOverlap(
        "socket:1",
        encodeRfAddress({ ...frame, on: "1040336384", off: "42", bits: "32" })
      )
    ).toBe(true)
    const p = createDefaultIpoProfile()
    const conflicting = {
      ...settings,
      locator: encodeRfAddress({ ...frame, on: "906118656", bits: "32" }),
    }
    expect(saveDraftOutput(p, null, conflicting)).toEqual({
      ok: false,
      reason: "duplicate_device",
    })
    expect(saveNativeDraftOutput(p, null, conflicting)).toEqual({
      ok: false,
      reason: "invalid_device",
    })
  })
  it("roundtrips private Shelly addresses without inventing identities", () => {
    expect(
      parseShellyAddress(encodeShellyAddress("192.168.0.16", "2"))
    ).toEqual({ ip: "192.168.0.16", channel: "2" })
    for (const ip of [
      "http://192.168.0.16/",
      "https://192.168.0.16/",
      "  192.168.0.16  ",
      "192.168.0.16/",
    ])
      expect(encodeShellyAddress(ip, "2")).toBe("shelly:192.168.0.16:2")
    expect(parseShellyAddress("shelly:192.168.0.16/:2")).toBeUndefined()
    for (const ip of [
      "http://192.168.0.16:81/",
      "http://192.168.0.16/rpc",
      "http://192.168.0.16/?x=1",
      "http://user@192.168.0.16/",
      "http://8.8.8.8/",
      "http://192.168.0.016/",
      "8.8.8.8",
      "127.0.0.1",
      "192.168.0.255",
      "192.168.0.016",
      "192.168.0.1/rpc",
      "192.168.0.1:80",
    ])
      expect(encodeShellyAddress(ip, "0")).toBe("")
    expect(encodeShellyAddress("192.168.0.16", "4")).toBe("")
  })
  it("persists both explicit addresses in the existing backup and stays unadmitted", () => {
    let p = emptyNativeInputDraft(createDefaultIpoProfile())
    expect(saveNativeDraftOutput(p, null, settings)).toEqual({
      ok: false,
      reason: "invalid_device",
    })
    const r = saveDraftOutput(p, null, settings)
    if (!r.ok) throw Error(r.reason)
    p = r.profile
    const s = saveNativeDraftOutput(p, null, {
      ...settings,
      driver: "shelly.switch_meter",
      label: "Meter relay",
      locator: encodeShellyAddress("192.168.0.16", "0"),
    })
    if (!s.ok) throw Error(s.reason)
    expect(validateIpoProfile(s.profile, { allowEmptyDevices: true })).toEqual(
      []
    )
    expect(
      parseIpoJson(JSON.stringify(s.profile), { allowEmptyDevices: true })
    ).toMatchObject({ success: true, profile: s.profile })
    expect(
      assessCrowPanelProfile(s.profile, { allowEmptyDevices: true })
        .applyEnabled
    ).toBe(false)
    expect(
      assessCrowPanelProfile(s.profile, { allowEmptyDevices: true })
        .matchesCurrentFirmware
    ).toBe(false)
  })
})
