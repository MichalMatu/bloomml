import { EFFECT_ROLE, PROCESS_CATALOG } from "./ipo-catalog"
import { MAX_IPO_LINKS } from "./ipo-profile-model"
import type { IpoProfileV2, Process, Actuator } from "./ipo-profile"

export function processEffect(process: Process, actuator: Actuator) {
  return PROCESS_CATALOG[process.kind].effects.find(
    (effect) => EFFECT_ROLE[effect] === actuator.role
  )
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
