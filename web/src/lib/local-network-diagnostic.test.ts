import { describe, expect, it } from "vitest"
import {
  isLocalDiagnosticOrigin,
  probeSnapshotLabel,
} from "./local-network-diagnostic"
describe("operator-local network diagnostics", () => {
  it("only admits explicit loopback browser origins", () => {
    for (const hostname of ["localhost", "127.0.0.1", "[::1]"])
      expect(isLocalDiagnosticOrigin({ hostname, protocol: "http:" })).toBe(
        true
      )
    for (const hostname of [
      "192.168.10.1",
      "localhost.example.com",
      "127.0.0.1.example.com",
      "0.0.0.0",
      "example.com",
      "",
    ])
      expect(isLocalDiagnosticOrigin({ hostname, protocol: "https:" })).toBe(
        false
      )
    expect(
      isLocalDiagnosticOrigin({ hostname: "localhost", protocol: "file:" })
    ).toBe(false)
  })
  it("never assigns an unbound controller snapshot to a locally entered target", () => {
    expect(probeSnapshotLabel(null)).toBe(
      "Target not verified in this USB session."
    )
    expect(
      probeSnapshotLabel({
        ip: "192.168.10.20",
        mac: "020203040506",
        generation: 4,
        component: 3,
      })
    ).toBe("Selected channel 3 at 192.168.10.20 (Gen 4)")
  })
})
