import { describe, expect, it } from "vitest"
import {
  canControl,
  parseIdentity,
  parseKnownSockets,
  parseSocketReport,
} from "./socket-console"

const identityLine =
  "status firmware_sha=abcdefabcdefabcdefabcdefabcdefabcdefabcd boot_id=1234abcd outputs=fake-locked rf_ready=1"
const maintenance =
  "maintenance mode=maintenance-locked status=0 enter_pending=0 exit_pending=0 rearm_pending=0 raw_pending=0 raw_result=1 raw_endpoint=1 raw_state=0 tx_status=1 tx_error=0 physical_state=unknown"
const identify =
  "socket_identify active=0 endpoint=1 completed=8 total=8 physical_state=unknown"
const report = maintenance + "\n" + identify

describe("socket console evidence", () => {
  it("admits only locked idle service", () => {
    expect(
      canControl(parseIdentity(identityLine), parseSocketReport(report))
    ).toBe(true)
    expect(
      canControl(
        parseIdentity(identityLine.replace("rf_ready=1", "rf_ready=0")),
        parseSocketReport(report)
      )
    ).toBe(false)
    expect(
      canControl(
        parseIdentity(identityLine.replace("fake-locked", "real-bounded")),
        parseSocketReport(report)
      )
    ).toBe(false)
    expect(
      canControl(
        parseIdentity(identityLine),
        parseSocketReport(report.replace("active=0", "active=1"))
      )
    ).toBe(false)
    expect(
      canControl(
        parseIdentity(identityLine),
        parseSocketReport(report.replace("maintenance-locked", "fault-locked"))
      )
    ).toBe(false)
  })
  it("rejects missing and malformed evidence", () => {
    expect(() =>
      parseIdentity(identityLine.replace("1234abcd", "unknown"))
    ).toThrow()
    expect(() => parseSocketReport(maintenance)).toThrow()
    expect(() =>
      parseSocketReport(report.replace("completed=8", "completed=9"))
    ).toThrow()
    expect(() =>
      parseSocketReport(
        report.replace("physical_state=unknown", "physical_state=on")
      )
    ).toThrow()
    expect(() =>
      parseSocketReport(report.replace("raw_pending=0", "raw_pending=2"))
    ).toThrow()
    expect(() => parseSocketReport(report + "\n" + identify)).toThrow()
  })
  it("reads actual firmware registry rather than draft names", () => {
    const rows = ["lamp:2", "fan:1", "humidifier:3"]
      .map((item) => {
        const [role, number] = item.split(":")
        return (
          "  " +
          role +
          " label=remote_socket_" +
          number +
          " on=1/0x1 off=2/0x2 bits=32 protocol=2 pulse_us=560 repeat=10 status=known"
        )
      })
      .join("\n")
    expect(parseKnownSockets(rows).map((s) => s.role)).toEqual([
      "fan",
      "lamp",
      "humidifier",
    ])
    expect(() =>
      parseKnownSockets(rows.replace("remote_socket_3", "remote_socket_1"))
    ).toThrow()
  })
})
