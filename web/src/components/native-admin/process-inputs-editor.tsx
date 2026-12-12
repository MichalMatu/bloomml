import { useState } from "react"
import { AppStack, AppStyled } from "@/components/app-chrome"
import { PROCESS_CATALOG, SIGNAL_ROLES } from "@/domain/ipo-catalog"
import type { SignalRole } from "@/domain/ipo-catalog"
import type { IpoProfileV2, Process } from "@/domain/ipo-profile"
import { processInputChoices } from "@/domain/ipo-process-inputs"
import { SensorSelect } from "./sensor-select"

export type EditProcessInput = (
  process: Process,
  role: SignalRole,
  priority: number,
  selected: string
) => boolean

export function ProcessInputsEditor({
  profile,
  process,
  edit,
}: {
  profile: IpoProfileV2
  process: Process
  edit: EditProcessInput
}) {
  const [error, setError] = useState(false)
  const definition = PROCESS_CATALOG[process.kind]
  return (
    <AppStack>
      <AppStyled as="p" layout="textSmFontMedium">
        Inputs
      </AppStyled>
      <AppStyled as="p" layout="textXsTextMutedForeground">
        Shared signal assignments · changes also appear in Input and other
        processes using the same signal.
      </AppStyled>
      {definition.required.map((role) => {
        const sources =
          profile.signals.find((s) => s.role === role)?.sources ?? []
        const label = SIGNAL_ROLES[role].label
        const extra =
          sources.length < 4 &&
          processInputChoices(profile, role, sources.length).length > 0
        return (
          <AppStack key={role} gap="sm">
            <AppStyled as="p" layout="textSmFontMedium">
              {label}
            </AppStyled>
            {!sources.length && !extra && (
              <AppStyled as="p" layout="textXsTextMutedForeground">
                No compatible sensor. Add one in Input.
              </AppStyled>
            )}
            {Array.from(
              { length: sources.length + (extra ? 1 : 0) },
              (_, priority) => {
                const source = sources[priority]
                const selected = source
                  ? source.device_id + "|" + source.channel
                  : "none"
                const choices = processInputChoices(profile, role, priority)
                if (
                  source &&
                  !choices.some((choice) => choice.value === selected)
                ) {
                  const device = profile.devices.find(
                    (d) => d.id === source.device_id
                  )
                  choices.push({
                    value: selected,
                    label:
                      (device?.label ?? "Missing device") + " · unavailable",
                  })
                }
                return (
                  <SensorSelect
                    key={priority}
                    label={
                      label +
                      " " +
                      (priority === 0 ? "primary" : "backup " + priority)
                    }
                    value={selected}
                    options={[
                      {
                        value: "none",
                        label: source
                          ? "Remove source"
                          : priority === 0
                            ? "Select primary"
                            : "Add backup " + priority,
                      },
                      ...choices,
                    ]}
                    change={(value) =>
                      setError(!edit(process, role, priority, value))
                    }
                  />
                )
              }
            )}
          </AppStack>
        )
      })}
      {error && (
        <p role="alert">
          Source unavailable. Check compatibility and existing assignments.
        </p>
      )}
    </AppStack>
  )
}
