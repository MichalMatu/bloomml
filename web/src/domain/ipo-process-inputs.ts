import { describeInputChannels } from "./ipo-input-settings"
import { PROCESS_CATALOG } from "./ipo-catalog"
import type { SignalRole } from "./ipo-catalog"
import { MAX_IPO_SIGNALS, MAX_IPO_SOURCES } from "./ipo-profile-model"
import type { IpoProfileV2, Process } from "./ipo-profile"

type Source = IpoProfileV2["signals"][number]["sources"][number]
const valueOf = (source: Source) => source.device_id + "|" + source.channel

// Processing edits the shared semantic binding, not a second per-process graph.
export function processInputChoices(
  profile: IpoProfileV2,
  role: SignalRole,
  priority: number
) {
  const sources = profile.signals.find((s) => s.role === role)?.sources ?? []
  return profile.devices
    .filter((d) => d.enabled)
    .flatMap((device) =>
      describeInputChannels(profile, device.id)
        .filter(
          (channel) =>
            channel.compatibleRoles.includes(role) &&
            !channel.bindings.some((binding) => binding.role !== role) &&
            !sources.some(
              (source, index) =>
                index !== priority &&
                source.device_id === device.id &&
                source.channel === channel.channel
            )
        )
        .map((channel) => ({
          value: valueOf({ device_id: device.id, channel: channel.channel }),
          label: device.label,
        }))
    )
}
export function editProcessInput(
  profile: IpoProfileV2,
  process: Process,
  role: SignalRole,
  priority: number,
  selected: string
): IpoProfileV2 | null {
  const actual = profile.processes.find((p) => p.id === process.id)
  if (
    !actual ||
    actual.kind !== process.kind ||
    PROCESS_CATALOG[actual.kind].protected ||
    !PROCESS_CATALOG[actual.kind].required.includes(role)
  )
    return null
  const binding = profile.signals.find((s) => s.role === role)
  const sources = [...(binding?.sources ?? [])]
  if (
    !Number.isInteger(priority) ||
    priority < 0 ||
    priority > sources.length ||
    priority >= MAX_IPO_SOURCES
  )
    return null
  if (selected === "none") {
    if (priority === sources.length) return profile
    sources.splice(priority, 1)
  } else {
    if (
      !processInputChoices(profile, role, priority).some(
        (choice) => choice.value === selected
      )
    )
      return null
    const [device_id, channel] = selected.split("|")
    sources[priority] = { device_id, channel }
  }
  if (!binding && profile.signals.length >= MAX_IPO_SIGNALS) return null
  return {
    ...profile,
    signals: binding
      ? profile.signals.map((s) => (s.role === role ? { ...s, sources } : s))
      : [...profile.signals, { role, sources }],
  }
}
