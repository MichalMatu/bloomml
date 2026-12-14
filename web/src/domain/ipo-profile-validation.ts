import { rfFrameKeys } from "./native-output-address"
import {
  DRIVER_CATALOG,
  EFFECT_ROLE,
  PROCESS_CATALOG,
  SIGNAL_ROLES,
  locatorMatches,
  validDriver,
  validEffect,
  validOutputRole,
  validProcessKind,
  validSignalRole,
} from "./ipo-catalog"
import type {
  DriverId,
  OutputRole,
  ProcessKind,
  SignalRole,
} from "./ipo-catalog"
import {
  MAX_IPO_DEVICES,
  MAX_IPO_SIGNALS,
  MAX_IPO_SOURCES,
  MAX_IPO_ACTUATORS,
  MAX_IPO_PROCESSES,
  MAX_IPO_LINKS,
} from "./ipo-profile-model"
import {
  keys,
  list,
  identifier,
  numberRange,
  unique,
} from "./ipo-validation-primitives"
import { validateIpoControl } from "./ipo-control-validation"

/** Strict DTO + graph validator. No eval, implicit driver detection, arbitrary command or output owner. */
export function validateIpoProfile(
  value: unknown,
  options: { allowEmptyDevices?: boolean } = {}
): string[] {
  const errors: string[] = []
  const root = keys(
    value,
    "profile",
    [
      "kind",
      "schema_version",
      "deployment_status",
      "profile_id",
      "board",
      "devices",
      "signals",
      "actuators",
      "processes",
      "links",
      "control",
    ],
    errors
  )
  if (!root) return errors
  if (
    root.kind !== "bloomml.device-profile" ||
    root.schema_version !== 2 ||
    root.deployment_status !== "draft_not_applied"
  ) {
    errors.push("profile: unsupported version/type/status")
  }
  identifier(root.profile_id, "profile_id", errors)
  if (
    typeof root.board !== "string" ||
    root.board.length < 2 ||
    root.board.length > 80
  ) {
    errors.push("board: invalid name")
  }
  const devices = list(root.devices, "devices", MAX_IPO_DEVICES, errors)
  if (devices.length === 0 && !options.allowEmptyDevices)
    errors.push("devices: at least one device required")
  const deviceSeen = new Set<string>()
  const locators = new Set<string>()
  const rfFrames = new Set<string>()
  const deviceMap = new Map<string, { driver: DriverId; enabled: boolean }>()
  for (const [i, item] of devices.entries()) {
    const p = "devices[" + i + "]"
    const d = keys(
      item,
      p,
      ["id", "label", "driver", "locator", "enabled"],
      errors
    )
    if (!d) continue
    identifier(d.id, p + ".id", errors)
    unique(d.id, deviceSeen, p + ".id", errors)
    if (typeof d.label !== "string" || !d.label.trim() || d.label.length > 80) {
      errors.push(p + ".label: 1–80 characters required")
    }
    if (!validDriver(d.driver)) {
      errors.push(p + ".driver: driver missing from catalog")
    }
    if (typeof d.enabled !== "boolean")
      errors.push(p + ".enabled: boolean required")
    if (
      typeof d.locator !== "string" ||
      d.locator.length > 80 ||
      (validDriver(d.driver) && !locatorMatches(d.driver, d.locator))
    ) {
      errors.push(p + ".locator: invalid address for selected driver")
    }
    if (
      validDriver(d.driver) &&
      typeof d.id === "string" &&
      typeof d.enabled === "boolean"
    ) {
      deviceMap.set(d.id, { driver: d.driver, enabled: d.enabled })
      if (d.driver === "rf433.binary_socket" && typeof d.locator === "string") {
        for (const key of rfFrameKeys(d.locator))
          unique(key, rfFrames, p + ".locator: RF frame", errors)
      }
      if (d.enabled && typeof d.locator === "string") {
        const endpoint = DRIVER_CATALOG[d.driver].transport + ":" + d.locator
        unique(endpoint, locators, p + ".locator", errors)
      }
    }
  }
  const signals = list(root.signals, "signals", MAX_IPO_SIGNALS, errors)
  if (signals.length === 0)
    errors.push("signals: at least one binding required")
  const signalSeen = new Set<string>()
  const assignedSignals = new Map<SignalRole, number>()
  for (const [i, item] of signals.entries()) {
    const p = "signals[" + i + "]"
    const s = keys(item, p, ["role", "sources"], errors)
    if (!s) continue
    if (!validSignalRole(s.role)) {
      errors.push(p + ".role: unknown signal role")
      continue
    }
    unique(s.role, signalSeen, p + ".role", errors)
    const sources = list(s.sources, p + ".sources", MAX_IPO_SOURCES, errors)
    assignedSignals.set(s.role, sources.length)
    const sourceSeen = new Set<string>()
    for (const [j, itemSource] of sources.entries()) {
      const q = p + ".sources[" + j + "]"
      const source = keys(itemSource, q, ["device_id", "channel"], errors)
      if (!source) continue
      identifier(source.device_id, q + ".device_id", errors)
      if (typeof source.channel !== "string" || !source.channel) {
        errors.push(q + ".channel: channel required")
        continue
      }
      unique(
        String(source.device_id) + ":" + source.channel,
        sourceSeen,
        q,
        errors
      )
      const device = deviceMap.get(String(source.device_id))
      if (!device) {
        errors.push(q + ": input device does not exist")
        continue
      }
      const channel = DRIVER_CATALOG[device.driver].channels.find(
        (c) => c.id === source.channel && c.direction === "input"
      )
      if (!channel || channel.unit !== SIGNAL_ROLES[s.role].unit) {
        errors.push(q + ": channel/type/unit incompatible with role " + s.role)
      }
    }
  }
  const actuators = list(root.actuators, "actuators", MAX_IPO_ACTUATORS, errors)
  const actuatorSeen = new Set<string>()
  const endpointSeen = new Set<string>()
  const actuatorMap = new Map<string, { role: OutputRole; device_id: string }>()
  for (const [i, item] of actuators.entries()) {
    const p = "actuators[" + i + "]"
    const a = keys(
      item,
      p,
      [
        "id",
        "device_id",
        "channel",
        "role",
        "safe_state",
        "min_on_ms",
        "min_off_ms",
      ],
      errors
    )
    if (!a) continue
    identifier(a.id, p + ".id", errors)
    identifier(a.device_id, p + ".device_id", errors)
    unique(a.id, actuatorSeen, p + ".id", errors)
    if (!validOutputRole(a.role)) errors.push(p + ".role: unknown device role")
    if (a.safe_state !== "off")
      errors.push(p + ".safe_state: safe OFF required")
    numberRange(a.min_on_ms, p + ".min_on_ms", 0, 3600000, errors, true)
    numberRange(a.min_off_ms, p + ".min_off_ms", 0, 3600000, errors, true)
    if (typeof a.channel !== "string" || !a.channel)
      errors.push(p + ".channel: channel required")
    const device = deviceMap.get(String(a.device_id))
    if (!device) {
      errors.push(p + ": output device does not exist")
    } else {
      const channel = DRIVER_CATALOG[device.driver].channels.find(
        (c) => c.id === a.channel && c.direction === "output"
      )
      if (!channel)
        errors.push(
          p + ": selected driver does not expose output " + String(a.channel)
        )
    }
    unique(
      String(a.device_id) + ":" + String(a.channel),
      endpointSeen,
      p + ": physical channel",
      errors
    )
    if (
      typeof a.id === "string" &&
      validOutputRole(a.role) &&
      typeof a.device_id === "string"
    ) {
      actuatorMap.set(a.id, { role: a.role, device_id: a.device_id })
    }
  }
  const processes = list(root.processes, "processes", MAX_IPO_PROCESSES, errors)
  if (processes.length === 0) errors.push("processes: process required")
  const processSeen = new Set<string>()
  const processMap = new Map<string, { kind: ProcessKind; enabled: boolean }>()
  let co2SafetyCount = 0
  for (const [i, item] of processes.entries()) {
    const p = "processes[" + i + "]"
    const x = keys(item, p, ["id", "kind", "enabled"], errors)
    if (!x) continue
    identifier(x.id, p + ".id", errors)
    unique(x.id, processSeen, p + ".id", errors)
    if (!validProcessKind(x.kind)) errors.push(p + ".kind: unknown process")
    if (typeof x.enabled !== "boolean")
      errors.push(p + ".enabled: boolean required")
    if (x.kind === "co2_safety") {
      co2SafetyCount += 1
      if (co2SafetyCount > 1)
        errors.push("processes: only one protected co2_safety process allowed")
      if (x.enabled !== true)
        errors.push(p + ": CO₂ protection cannot be disabled in the profile")
    }
    if (
      typeof x.id === "string" &&
      validProcessKind(x.kind) &&
      typeof x.enabled === "boolean"
    ) {
      processMap.set(x.id, { kind: x.kind, enabled: x.enabled })
    }
  }
  if (co2SafetyCount === 0)
    errors.push("processes: protected co2_safety role missing")
  const links = list(root.links, "links", MAX_IPO_LINKS, errors)
  const linkSeen = new Set<string>()
  for (const [i, item] of links.entries()) {
    const p = "links[" + i + "]"
    const link = keys(item, p, ["process_id", "actuator_id", "effect"], errors)
    if (!link) continue
    identifier(link.process_id, p + ".process_id", errors)
    identifier(link.actuator_id, p + ".actuator_id", errors)
    unique(
      String(link.process_id) +
        ":" +
        String(link.actuator_id) +
        ":" +
        String(link.effect),
      linkSeen,
      p,
      errors
    )
    const process = processMap.get(String(link.process_id))
    const actuator = actuatorMap.get(String(link.actuator_id))
    if (!process) errors.push(p + ": process does not exist")
    if (!actuator) errors.push(p + ": output does not exist")
    if (!validEffect(link.effect)) {
      errors.push(p + ".effect: unknown effect")
    } else {
      if (
        process &&
        !PROCESS_CATALOG[process.kind].effects.includes(link.effect)
      ) {
        errors.push(p + ": process cannot produce effect " + link.effect)
      }
      if (actuator && EFFECT_ROLE[link.effect] !== actuator.role) {
        errors.push(
          p +
            ": effect " +
            link.effect +
            " is incompatible with output role " +
            actuator.role
        )
      }
    }
  }
  errors.push(...validateIpoControl(root.control))
  return errors
}
