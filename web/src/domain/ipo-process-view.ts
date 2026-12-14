import {
  DRIVER_CATALOG,
  EFFECT_ROLE,
  OUTPUT_ROLES,
  PROCESS_CATALOG,
  SIGNAL_ROLES,
} from "./ipo-catalog"
import { MAX_IPO_LINKS } from "./ipo-profile-model"
import type { IpoProfileV2, Process, Actuator } from "./ipo-profile"

export function outputLabel(profile: IpoProfileV2, actuator: Actuator) {
  const name = profile.devices.find((d) => d.id === actuator.device_id)?.label
  const role = OUTPUT_ROLES[actuator.role]
  if (!name) return role
  return name.split("·").at(-1)?.trim().toLowerCase() === role.toLowerCase()
    ? name
    : name + " · " + role
}
export function processEffect(process: Process, actuator: Actuator) {
  return PROCESS_CATALOG[process.kind].effects.find(
    (effect) => EFFECT_ROLE[effect] === actuator.role
  )
}
export function processInputs(profile: IpoProfileV2, process: Process) {
  return PROCESS_CATALOG[process.kind].required.map((role) => {
    const candidates =
      profile.signals.find((s) => s.role === role)?.sources ?? []
    const sources = candidates.flatMap((source) => {
      const device = profile.devices.find((d) => d.id === source.device_id)
      return device?.enabled &&
        DRIVER_CATALOG[device.driver].channels.some(
          (c) =>
            c.id === source.channel &&
            c.direction === "input" &&
            c.unit === SIGNAL_ROLES[role].unit
        )
        ? [device.label]
        : []
    })
    return { role, label: SIGNAL_ROLES[role].label, sources }
  })
}
export function availableProcessOutputs(
  profile: IpoProfileV2,
  process: Process
) {
  return profile.actuators.filter((actuator) => {
    const effect = processEffect(process, actuator)
    return (
      effect !== undefined &&
      !profile.links.some(
        (link) =>
          link.process_id === process.id &&
          link.actuator_id === actuator.id &&
          link.effect === effect
      )
    )
  })
}
export function addDraftProcessLink(
  profile: IpoProfileV2,
  processId: string,
  outputId: string
): IpoProfileV2 | null {
  const process = profile.processes.find((p) => p.id === processId)
  const actuator = profile.actuators.find((a) => a.id === outputId)
  if (!process || !actuator || profile.links.length >= MAX_IPO_LINKS) return null
  const effect = processEffect(process, actuator)
  if (
    !effect ||
    profile.links.some(
      (l) =>
        l.process_id === processId &&
        l.actuator_id === outputId &&
        l.effect === effect
    )
  )
    return null
  return {
    ...profile,
    links: [
      ...profile.links,
      { process_id: processId, actuator_id: outputId, effect },
    ],
  }
}
