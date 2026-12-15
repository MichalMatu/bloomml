import { describe, it, expect } from "vitest"
import {
  assessIpoProfile,
  createDefaultIpoProfile,
  validateIpoProfile,
} from "./ipo-profile"
import {
  saveDraftOutput,
  saveNativeDraftOutput,
  draftOutputDevices,
} from "./ipo-output-settings"
import { emptyNativeInputDraft } from "./native-ble-sensors"
import type { OutputSettings } from "./ipo-output-settings"
import { DRIVER_CATALOG } from "./ipo-catalog"
import {
  disableOrphanLightSchedule,
  removeDraftDevice,
  removeDraftActuator,
} from "./ipo-draft-graph"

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

describe("native role-first draft outputs", () => {
  it("adds fan, heater and humidifier using catalog effects without manual wiring", () => {
    const initial = emptyNativeInputDraft(createDefaultIpoProfile())
    const before = structuredClone(initial)
    let p = initial
    for (const [role, locator] of [
      ["exhaust_fan", "socket:1"],
      ["heater", "socket:2"],
      ["humidifier", "socket:3"],
    ] as const) {
      const result = saveNativeDraftOutput(p, null, {
        ...settings,
        role,
        locator,
        label: role,
      })
      if (!result.ok) throw Error(result.reason)
      p = result.profile
    }
    const effects = p.links.map((link) => [
      p.processes.find((x) => x.id === link.process_id)?.kind,
      p.actuators.find((x) => x.id === link.actuator_id)?.role,
      link.effect,
    ])
    expect(effects).toEqual(
      expect.arrayContaining([
        ["temperature", "exhaust_fan", "ventilate"],
        ["humidity", "exhaust_fan", "ventilate"],
        ["co2_safety", "exhaust_fan", "ventilate"],
        ["temperature", "heater", "heat"],
        ["humidity", "humidifier", "humidify"],
      ])
    )
    expect(effects).toHaveLength(5)
    expect(validateIpoProfile(p)).toEqual([])
    expect(p.deployment_status).toBe("draft_not_applied")
    expect(p.control).toEqual(before.control)
    expect(initial).toEqual(before)
  })
  it("preserves unchanged links and remaps only the edited output role", () => {
    const p = createDefaultIpoProfile()
    const before = structuredClone(p)
    const result = saveNativeDraftOutput(p, "fan_socket", {
      ...settings,
      locator: "socket:1",
      label: "Renamed",
    })
    if (!result.ok) throw Error(result.reason)
    expect(result.profile.links).toEqual(p.links)
    const changed = saveNativeDraftOutput(p, "fan_socket", {
      ...settings,
      locator: "socket:1",
      role: "heater",
    })
    if (!changed.ok) throw Error(changed.reason)
    const actuator = changed.profile.actuators.find(
      (a) => a.device_id === "fan_socket"
    )!
    expect(actuator.role).toBe("heater")
    expect(
      changed.profile.links
        .filter((l) => l.actuator_id === actuator.id)
        .map((l) => l.effect)
    ).toEqual(["heat"])
    expect(
      changed.profile.links.filter((l) => l.actuator_id !== actuator.id)
    ).toEqual(p.links.filter((l) => l.actuator_id !== actuator.id))
    expect(validateIpoProfile(changed.profile)).toEqual([])
    expect(p).toEqual(before)
  })
  it("does not enable or invent planned processes", () => {
    const p = emptyNativeInputDraft(createDefaultIpoProfile())
    const result = saveNativeDraftOutput(p, null, {
      ...settings,
      locator: "socket:1",
      role: "co2_doser",
    })
    if (!result.ok) throw Error(result.reason)
    expect(result.profile.processes).toEqual(p.processes)
    expect(result.profile.links).toEqual([])
  })
})

describe("native Shelly endpoint capacity", () => {
  const shelly = (locator: string): OutputSettings => ({
    ...settings,
    driver: "shelly.switch_meter",
    locator,
    label: locator,
  })
  it("supports one channel, a multi-channel subset, mixed inventory and reassignment without requiring six", () => {
    let p = emptyNativeInputDraft(createDefaultIpoProfile())
    for (const locator of [
      "shelly:192.168.1.20:2",
      "shelly:192.168.1.20:0",
      "shelly:192.168.1.21:0",
    ]) {
      const result = saveNativeDraftOutput(p, null, shelly(locator))
      if (!result.ok) throw Error(result.reason)
      p = result.profile
    }
    const first = p.devices.find((d) => d.locator === "shelly:192.168.1.20:2")!
    expect(
      saveNativeDraftOutput(p, first.id, shelly("shelly:192.168.1.20:0"))
    ).toEqual({ ok: false, reason: "duplicate_device" })
    const changed = saveNativeDraftOutput(
      p,
      first.id,
      shelly("shelly:192.168.1.20:3")
    )
    if (!changed.ok) throw Error(changed.reason)
    expect(
      changed.profile.devices.find((d) => d.id === first.id)?.locator
    ).toBe("shelly:192.168.1.20:3")
    expect(changed.profile.devices.length).toBe(p.devices.length)
    expect(changed.profile.deployment_status).toBe("draft_not_applied")
  })
  it("rejects a seventh enabled Shelly endpoint atomically and allows a disabled draft", () => {
    let p = emptyNativeInputDraft(createDefaultIpoProfile())
    for (const locator of [
      "shelly:192.168.1.20:0",
      "shelly:192.168.1.20:1",
      "shelly:192.168.1.20:2",
      "shelly:192.168.1.20:3",
      "shelly:192.168.1.21:0",
      "shelly:192.168.1.22:0",
    ]) {
      const result = saveNativeDraftOutput(p, null, shelly(locator))
      if (!result.ok) throw Error(result.reason)
      p = result.profile
    }
    const before = structuredClone(p)
    const seventh = shelly("shelly:192.168.1.23:0")
    expect(saveNativeDraftOutput(p, null, seventh)).toEqual({
      ok: false,
      reason: "capacity",
    })
    expect(p).toEqual(before)
    const disabled = saveNativeDraftOutput(p, null, {
      ...seventh,
      enabled: false,
    })
    if (!disabled.ok) throw Error(disabled.reason)
    const device = disabled.profile.devices.find(
      (d) => d.locator === seventh.locator
    )!
    expect(saveNativeDraftOutput(disabled.profile, device.id, seventh)).toEqual(
      { ok: false, reason: "capacity" }
    )
  })
})

describe("native single Shelly draft for neutral Preview", () => {
  it("uses the implemented driver and preserves canonical disabled goal links", () => {
    const p = emptyNativeInputDraft(createDefaultIpoProfile())
    p.processes = p.processes.map((process) =>
      process.kind === "temperature" || process.kind === "humidity"
        ? { ...process, enabled: false }
        : process
    )
    expect(p.processes.find((x) => x.kind === "light_schedule")?.enabled).toBe(
      false
    )
    const result = saveNativeDraftOutput(p, null, {
      ...settings,
      driver: "shelly.switch_meter",
      locator: "shelly:192.168.1.20:0",
    })
    if (!result.ok) throw Error(result.reason)
    expect(DRIVER_CATALOG["shelly.switch_meter"].status).toBe(
      "present_in_firmware"
    )
    expect(DRIVER_CATALOG["gpio.relay"].status).toBe("proposed")
    expect(result.profile.links.map((link) => link.process_id).sort()).toEqual(
      p.processes
        .filter((x) =>
          ["temperature", "humidity", "co2_safety"].includes(x.kind)
        )
        .map((x) => x.id)
        .sort()
    )
    expect(result.profile.processes).toEqual(p.processes)
    expect(
      validateIpoProfile(result.profile, { allowEmptyDevices: true })
    ).toEqual([])
    expect(assessIpoProfile(result.profile).join(" ")).not.toContain(
      "planned driver"
    )
    expect(result.profile.deployment_status).toBe("draft_not_applied")
    const light = saveNativeDraftOutput(result.profile, null, {
      ...settings,
      driver: "shelly.switch_meter",
      locator: "shelly:192.168.1.20:1",
      role: "light",
    })
    if (!light.ok) throw Error(light.reason)
    expect(
      light.profile.processes.find((x) => x.kind === "light_schedule")?.enabled
    ).toBe(true)
  })
})

describe("native light role availability", () => {
  it("clears orphan schedule after removing the last light and preserves other goals", () => {
    const p = createDefaultIpoProfile()
    const before = structuredClone(p)
    const withoutDevice = disableOrphanLightSchedule(
      removeDraftDevice(p, "lamp_socket")
    )
    const withoutActuator = disableOrphanLightSchedule(
      removeDraftActuator(p, "lamp")
    )
    for (const next of [withoutDevice, withoutActuator]) {
      expect(next.processes).toEqual(
        p.processes.map((process) =>
          process.kind === "light_schedule"
            ? { ...process, enabled: false }
            : process
        )
      )
      expect(next.links.some((link) => link.actuator_id === "lamp")).toBe(false)
      expect(validateIpoProfile(next)).toEqual([])
    }
    expect(disableOrphanLightSchedule(p)).toBe(p)
    expect(p).toEqual(before)
  })
  it("repairs an older native draft with an orphan light schedule on an output edit", () => {
    const p = emptyNativeInputDraft(createDefaultIpoProfile())
    p.processes = p.processes.map((process) =>
      process.kind === "light_schedule"
        ? { ...process, enabled: true }
        : process
    )
    const old = structuredClone(p)
    const result = saveNativeDraftOutput(p, null, {
      ...settings,
      driver: "shelly.switch_meter",
      locator: "shelly:192.168.1.20:0",
    })
    if (!result.ok) throw Error(result.reason)
    expect(
      result.profile.processes.find((x) => x.kind === "light_schedule")?.enabled
    ).toBe(false)
    expect(result.profile.links).toHaveLength(3)
    expect(p).toEqual(old)
    const changed = saveNativeDraftOutput(
      result.profile,
      result.profile.devices[0].id,
      {
        ...settings,
        driver: "shelly.switch_meter",
        locator: "shelly:192.168.1.20:0",
        label: "Renamed",
      }
    )
    if (!changed.ok) throw Error(changed.reason)
    expect(changed.profile.links).toEqual(result.profile.links)
    expect(changed.profile.processes).toEqual(result.profile.processes)
  })
})
