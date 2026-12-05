import { describe, expect, it } from "vitest"
import {
  decodeNetworkStatus,
  decodeNetworkScan,
  encodeWifiRequest,
} from "./native-network"

const sta = {
  schema_version: 1,
  configured_mode: "sta",
  active_mode: "sta",
  sta_ip: "192.168.1.20",
  ap_ip: null,
  configuration_available: false,
  setup_access: false,
  operation: "idle",
}

describe("network status contract", () => {
  it("reports evidence without copying secret fields", () => {
    expect(
      decodeNetworkStatus({ ...sta, password: "synthetic" })
    ).not.toHaveProperty("password")
    expect(decodeNetworkStatus(sta).sta_ip).toBe("192.168.1.20")
  })
  it("distinguishes recovery AP from configured STA", () => {
    expect(
      decodeNetworkStatus({
        ...sta,
        active_mode: "ap_sta",
        sta_ip: null,
        ap_ip: "192.168.4.1",
        setup_access: true,
        configuration_available: true,
      }).active_mode
    ).toBe("ap_sta")
  })
  it("rejects malformed or contradictory data", () => {
    for (const data of [
      null,
      {},
      { ...sta, sta_ip: "0.0.0.0" },
      { ...sta, sta_ip: "192.168.1.256" },
      { ...sta, active_mode: "ap" },
      { ...sta, configuration_available: true },
      { ...sta, schema_version: 2 },
    ])
      expect(() => decodeNetworkStatus(data)).toThrow()
  })
  it("encodes exact bounded private request bodies", () => {
    expect(encodeWifiRequest("ap", "", "")).toBe("ap")
    expect(encodeWifiRequest("sta", "a", "12345678")).toBe(
      "sta 61 3132333435363738"
    )
    expect(encodeWifiRequest("ap_sta", "", "12345678", "ff")).toBe(
      "ap_sta ff 3132333435363738"
    )
    expect(() => encodeWifiRequest("sta", "a".repeat(33), "12345678")).toThrow()
    expect(() => encodeWifiRequest("sta", "a", "short")).toThrow()
    expect(() => encodeWifiRequest("sta", "", "12345678", "00")).toThrow()
  })
  it("bounds and deduplicates scan results", () => {
    const item = { ssid_hex: "6162", rssi: -45, supported: true }
    expect(
      decodeNetworkScan({ state: "ready", networks: [item, item] }).networks
    ).toEqual([{ ...item, ssid: "ab" }])
    expect(() =>
      decodeNetworkScan({ state: "ready", networks: Array(13).fill(item) })
    ).toThrow()
    expect(() =>
      decodeNetworkScan({
        state: "ready",
        networks: [{ ...item, ssid_hex: "00" }],
      })
    ).toThrow()
  })
})
