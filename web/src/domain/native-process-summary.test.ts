import { describe, it, expect } from "vitest"
import { createDefaultIpoProfile } from "./ipo-profile"
import { processCardSummary } from "./native-process-summary"
import { outputLabel } from "./ipo-process-view"
import type { StatusSection } from "./native-status-view"

describe("processing card evidence", () => {
  const profile = createDefaultIpoProfile()
  const sections: StatusSection[] = [
    {
      title: "Sensors",
      rows: [
        { label: "Temperature", value: "22.3 °C" },
        { label: "Humidity", value: "42 %" },
        { label: "CO₂", value: "781 ppm" },
      ],
    },
    {
      title: "Controller",
      rows: [{ label: "RTC clock", value: "10/12/2026, 21:05:22 · Warsaw" }],
    },
  ]
  it("separates active controller readings and editable day/night targets", () => {
    expect(
      processCardSummary("temperature", profile.control, sections)
    ).toEqual({
      reading: "22.3 °C",
      label: "Controller temperature",
      target: "Draft targets · 24.5°C / 21.5°C",
    })
    expect(
      processCardSummary("humidity", profile.control, sections).reading
    ).toBe("42 %")
    expect(
      processCardSummary("light_schedule", profile.control, sections).target
    ).toBe("Draft schedule · 06:00–22:00")
  })
  it("does not invent readings or replace unavailable evidence with draft values", () => {
    expect(processCardSummary("temperature", profile.control, []).reading).toBe(
      "Unavailable"
    )
    expect(
      processCardSummary("irrigation", profile.control, sections).reading
    ).toBe("—")
    expect(
      processCardSummary("co2_safety", profile.control, sections).target
    ).toBe("")
    const stale = [
      {
        title: "Sensors",
        rows: [{ label: "Temperature", value: "22.3 °C · stale" }],
      },
    ]
    expect(
      processCardSummary("temperature", profile.control, stale).reading
    ).toContain("stale")
  })
  it("does not duplicate output role already present in the device name", () => {
    const actuator = profile.actuators.find((a) => a.role === "exhaust_fan")!
    const device = profile.devices.find((d) => d.id === actuator.device_id)!
    const renamed = {
      ...profile,
      devices: profile.devices.map((d) =>
        d.id === device.id ? { ...d, label: "Socket 1 · Exhaust" } : d
      ),
    }
    expect(outputLabel(renamed, actuator)).toBe("Socket 1 · Exhaust")
    const custom = {
      ...renamed,
      devices: renamed.devices.map((d) =>
        d.id === device.id ? { ...d, label: "Socket 1" } : d
      ),
    }
    expect(outputLabel(custom, actuator)).toBe("Socket 1 · Exhaust")
  })
})
