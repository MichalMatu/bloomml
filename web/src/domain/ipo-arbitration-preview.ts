import { PROCESS_CATALOG } from "./ipo-catalog"
import type { Effect } from "./ipo-catalog"
import type { IpoProfileV2 } from "./ipo-profile-model"
import { validateIpoProfile } from "./ipo-profile-validation"

/** Semantic preview ONLY. These are never RF/GPIO commands and no code here has a transport. */
export type ProposedIntent = {
  process_id: string
  actuator_id: string
  effect: Effect
  level: number
}
export type SymbolicDecision = {
  actuator_id: string
  level: number
  contributors: string[]
  status: "symbolic_preview"
}
export function previewOutputArbitration(
  profile: IpoProfileV2,
  proposals: readonly ProposedIntent[]
): { decisions: SymbolicDecision[]; rejected: string[] } {
  const rejected: string[] = []
  if (validateIpoProfile(profile).length) {
    return {
      decisions: [],
      rejected: ["Invalid profile: arbitration preview locked."],
    }
  }
  const processes = new Map(profile.processes.map((p) => [p.id, p]))
  const actuators = new Map(profile.actuators.map((a) => [a.id, a]))
  const devices = new Map(profile.devices.map((d) => [d.id, d]))
  const decisions = new Map<string, SymbolicDecision>()
  for (const proposal of proposals) {
    const process = processes.get(proposal.process_id)
    const actuator = actuators.get(proposal.actuator_id)
    const linked = profile.links.some(
      (l) =>
        l.process_id === proposal.process_id &&
        l.actuator_id === proposal.actuator_id &&
        l.effect === proposal.effect
    )
    if (
      !process?.enabled ||
      PROCESS_CATALOG[process.kind].protected ||
      !actuator ||
      !devices.get(actuator.device_id)?.enabled ||
      !linked ||
      !Number.isFinite(proposal.level) ||
      proposal.level < 0 ||
      proposal.level > 1
    ) {
      rejected.push(
        proposal.process_id +
          "→" +
          proposal.actuator_id +
          ": incompatible/inactive proposal"
      )
      continue
    }
    const current = decisions.get(actuator.id) ?? {
      actuator_id: actuator.id,
      level: 0,
      contributors: [],
      status: "symbolic_preview" as const,
    }
    current.level = Math.max(current.level, proposal.level)
    current.contributors.push(proposal.process_id)
    decisions.set(actuator.id, current)
  }
  return { decisions: [...decisions.values()], rejected }
}
