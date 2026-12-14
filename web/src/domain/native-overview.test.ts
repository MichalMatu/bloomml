import { describe, it, expect } from "vitest"
import {
  dashboardSummary,
  liveOutputSections,
  engineComparisonRows,
  engineOutputStatus,
} from "./native-overview"
import type { StatusSection } from "./native-status-view"
describe("native read-only overview", () => {
  it("shows current evidence and never retains prior values after disconnect", () => {
    const sections: StatusSection[] = [
      {
        title: "Sensors",
        rows: [
          { label: "Temperature", value: "22.5 °C" },
          { label: "Humidity", value: "41 % · stale" },
        ],
      },
      {
        title: "Processing",
        rows: [
          { label: "Mode", value: "ml_shadow" },
          { label: "Decision", value: "Rule · ok" },
          { label: "Active temperature goal", value: "25 °C" },
          { label: "Safety status", value: "locked" },
        ],
      },
    ]
    expect(dashboardSummary(sections, true)).toMatchObject({
      temperature: "22.5 °C",
      humidity: "41 % · stale",
      co2: "Unavailable",
      decision: "Rule · ok",
      activeTemperature: "25 °C",
      safety: "locked",
    })
    expect(
      Object.values(dashboardSummary(sections, false)).every(
        (v) => v === "Unavailable"
      )
    ).toBe(true)
  })
  it("preserves independent output evidence without pretending a request is physical readback", () => {
    const status: StatusSection[] = [
      {
        kind: "output",
        title: "Output 1",
        rows: [
          { label: "Request", value: "100% · Rule" },
          { label: "Physical readback", value: "Unavailable" },
        ],
      },
      { title: "Sensors", rows: [] },
    ]
    const meters: StatusSection[] = [
      {
        title: "Shelly 1",
        rows: [
          { label: "Relay", value: "OFF" },
          { label: "Power", value: "0 W" },
        ],
      },
    ]
    expect(liveOutputSections(status, meters, true)).toEqual([
      status[0],
      meters[0],
    ])
    expect(
      liveOutputSections(status, meters, false)
        .flatMap((s) => s.rows)
        .every((r) => r.value === "Unavailable")
    ).toBe(true)
    expect(status[0].rows[0].value).toBe("100% · Rule")
  })
})

describe("control engine comparison", () => {
  it("orders ML first and keeps actual rule/shadow values distinct", () => {
    const rows = engineComparisonRows([
      {
        title: "Processing",
        rows: [
          { label: "Exhaust (Rule / Shadow)", value: "3% / 55%", detail: true },
          {
            label: "Humidification (Rule / Shadow)",
            value: "89% / 0%",
            detail: true,
          },
          {
            label: "Cooling (Rule / Shadow)",
            value: "0% / Unavailable",
            detail: true,
          },
        ],
      },
    ])
    expect(rows).toHaveLength(6)
    expect(rows.find((r) => r.label === "Exhaust")).toEqual({
      label: "Exhaust",
      ml: "55%",
      rule: "3%",
    })
    expect(rows.find((r) => r.label === "Humidification")).toEqual({
      label: "Humidification",
      ml: "0%",
      rule: "89%",
    })
    expect(rows.find((r) => r.label === "Cooling")).toEqual({
      label: "Cooling",
      ml: "—",
      rule: "0%",
    })
    expect(
      engineComparisonRows([]).every((r) => r.ml === "—" && r.rule === "—")
    ).toBe(true)
  })
  it("shows a known lock/fault in readable language and does not mask unknown states", () => {
    expect(engineOutputStatus("boot_locked · actuator_fault_latched")).toBe(
      "Outputs locked · actuator fault"
    )
    expect(engineOutputStatus("Unavailable")).toBe("Unavailable")
    expect(engineOutputStatus("unknown_state · fault")).toBe(
      "unknown_state · fault"
    )
  })
})
