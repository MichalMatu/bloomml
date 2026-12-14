import type { SignalRole } from "./ipo-catalog"
import type { IpoProfileV2 } from "./ipo-profile"

export function nextProfileId(prefix: string, ids: readonly string[]): string {
  let n = 1
  while (ids.includes(prefix + n)) n++
  return prefix + n
}

// Native draft only: no orphan enabled light schedule when the last light
// mapping is removed. Never enable a goal or alter imported process links.
export function disableOrphanLightSchedule(
  profile: IpoProfileV2
): IpoProfileV2 {
  if (
    profile.actuators.some((a) => a.role === "light") ||
    !profile.processes.some((p) => p.kind === "light_schedule" && p.enabled)
  )
    return profile
  return {
    ...profile,
    processes: profile.processes.map((p) =>
      p.kind === "light_schedule" ? { ...p, enabled: false } : p
    ),
  }
}

function parseSource(
  value: string
): { device_id: string; channel: string } | null {
  if (value === "none") return null
  const [device_id, channel] = value.split("|")
  return device_id && channel ? { device_id, channel } : null
}

export function removeDraftDevice(
  previous: IpoProfileV2,
  id: string
): IpoProfileV2 {
  const detached = previous.actuators
    .filter((a) => a.device_id === id)
    .map((a) => a.id)
  return {
    ...previous,
    devices: previous.devices.filter((d) => d.id !== id),
    signals: previous.signals.map((s) => ({
      ...s,
      sources: s.sources.filter((source) => source.device_id !== id),
    })),
    actuators: previous.actuators.filter((a) => a.device_id !== id),
    links: previous.links.filter(
      (link) => !detached.includes(link.actuator_id)
    ),
  }
}

export function updateDraftSignalSource(
  previous: IpoProfileV2,
  role: SignalRole,
  priority: number,
  selected: string
): IpoProfileV2 {
  const binding = previous.signals.find((s) => s.role === role) ?? {
    role,
    sources: [],
  }
  const updated = [...binding.sources]
  const item = parseSource(selected)
  if (item) updated[priority] = item
  else updated.splice(priority, 1)
  const sources = updated.filter((s) => s != null)
  const signals = previous.signals.filter((s) => s.role !== role)
  return { ...previous, signals: [...signals, { role, sources }] }
}

export function removeDraftActuator(
  previous: IpoProfileV2,
  id: string
): IpoProfileV2 {
  return {
    ...previous,
    actuators: previous.actuators.filter((a) => a.id !== id),
    links: previous.links.filter((link) => link.actuator_id !== id),
  }
}

export function removeDraftProcessLinks(
  previous: IpoProfileV2,
  id: string
): IpoProfileV2 {
  return {
    ...previous,
    processes: previous.processes.filter((p) => p.id !== id),
    links: previous.links.filter((link) => link.process_id !== id),
  }
}

export function removeDraftLink(
  previous: IpoProfileV2,
  index: number
): IpoProfileV2 {
  return {
    ...previous,
    links: previous.links.filter((_, i) => i !== index),
  }
}
