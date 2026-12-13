import { describe, expect, it } from "vitest"
import hardware from "../../../src/climate/rf433/Rf433HardwareConfig.h?raw"
import { availableRfPresets, RF_PRESETS } from "./native-rf-presets"
import { createDefaultIpoProfile } from "./ipo-profile"
import { emptyNativeInputDraft } from "./native-ble-sensors"

describe("fixed RF presets", () => {
  it("matches the existing firmware ON/OFF frame definitions", () => {
    for (const [i, p] of RF_PRESETS.entries()) {
      expect(hardware).toContain(
        "kRemoteSocket" +
          (i + 1) +
          "On{{" +
          p.on +
          "U, " +
          p.bits +
          "U, " +
          p.protocol +
          "U}, " +
          p.repeat +
          "U, " +
          p.pulseUs +
          "U}"
      )
      expect(hardware).toContain(
        "kRemoteSocket" +
          (i + 1) +
          "Off{{" +
          p.off +
          "U, " +
          p.bits +
          "U, " +
          p.protocol +
          "U}, " +
          p.repeat +
          "U, " +
          p.pulseUs +
          "U}"
      )
    }
  })
  it("offers only unused fixed profiles but preserves the edited binding", () => {
    const p = createDefaultIpoProfile()
    expect(availableRfPresets(p.devices)).toEqual([])
    expect(
      availableRfPresets(p.devices, "fan_socket").map((x) => x.locator)
    ).toEqual(["socket:1"])
    expect(availableRfPresets(emptyNativeInputDraft(p).devices)).toHaveLength(3)
  })
})
