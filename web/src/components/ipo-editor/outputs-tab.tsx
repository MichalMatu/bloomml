import { AppFormField, AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import { OUTPUT_ROLES } from "@/domain/ipo-catalog"
import type { OutputRole } from "@/domain/ipo-catalog"
import { outputChannels } from "@/domain/ipo-profile"
import type { Actuator, Device } from "@/domain/ipo-profile"
import { Pick } from "./pick"
import { option } from "./select-option"

export function IpoOutputsTab({
  actuators,
  outputDevices,
  newOutputRole,
  setNewOutputRole,
  canAddActuator,
  addActuator,
  changeActuator,
  removeActuator,
  hideAdd = false,
}: {
  hideAdd?: boolean
  actuators: readonly Actuator[]
  outputDevices: readonly Device[]
  newOutputRole: OutputRole
  setNewOutputRole: (role: OutputRole) => void
  canAddActuator: boolean
  addActuator: () => void
  changeActuator: (id: string, patch: Partial<Actuator>) => void
  removeActuator: (id: string) => void
}) {
  return (
    <>
      <Card>
        <CardHeader>
          <CardTitle>Output mapping</CardTitle>
          <CardDescription>
            Map each logical output to a physical device. Current firmware uses
            three fixed RF433 outputs. The safe state is OFF.
          </CardDescription>
        </CardHeader>
        <AppStyled as="CardContent" layout="spaceY4">
          <AppStyled as="div" layout="gridGap3LgGridCols2">
            {actuators.map((a) => (
              <AppStyled key={a.id} as="div" layout="spaceY3RoundedLgBorderP3">
                <AppStyled as="div" layout="flexItemsCenterJustifyBetween">
                  <AppStyled as="p" layout="textSmFontSemibold">
                    {a.id}
                  </AppStyled>
                  <Button
                    type="button"
                    variant="ghost"
                    onClick={() => removeActuator(a.id)}
                  >
                    Remove
                  </Button>
                </AppStyled>
                <AppStyled as="div" layout="gridGap3SmGridCols2">
                  <Pick
                    id={a.id + "_role"}
                    label="Role"
                    value={a.role}
                    options={Object.entries(OUTPUT_ROLES).map(
                      ([value, label]) => option(value, label)
                    )}
                    onChange={(v) =>
                      changeActuator(a.id, { role: v as OutputRole })
                    }
                  />
                  <Pick
                    id={a.id + "_device"}
                    label="Physical device"
                    value={a.device_id}
                    options={outputDevices.map((d) =>
                      option(d.id, d.label + " · " + d.locator)
                    )}
                    onChange={(v) => {
                      const device = outputDevices.find((d) => d.id === v)
                      const channel = device
                        ? outputChannels(device.driver)[0]
                        : undefined
                      if (channel)
                        changeActuator(a.id, { device_id: v, channel })
                    }}
                  />
                  <AppFormField label="Minimum ON (ms)" htmlFor={a.id + "_on"}>
                    <Input
                      id={a.id + "_on"}
                      type="number"
                      min={0}
                      max={3600000}
                      step={1000}
                      value={a.min_on_ms}
                      onChange={(e) =>
                        changeActuator(a.id, {
                          min_on_ms: Number(e.target.value),
                        })
                      }
                    />
                  </AppFormField>
                  <AppFormField
                    label="Minimum OFF (ms)"
                    htmlFor={a.id + "_off"}
                  >
                    <Input
                      id={a.id + "_off"}
                      type="number"
                      min={0}
                      max={3600000}
                      step={1000}
                      value={a.min_off_ms}
                      onChange={(e) =>
                        changeActuator(a.id, {
                          min_off_ms: Number(e.target.value),
                        })
                      }
                    />
                  </AppFormField>
                </AppStyled>
                <AppStyled as="p" layout="textXsTextMutedForeground">
                  Channel: {a.channel} · fail-safe OFF · no direct commands
                  GPIO/RF
                </AppStyled>
              </AppStyled>
            ))}
          </AppStyled>
          {!hideAdd && (
            <AppStyled as="div" layout="flexFlexWrapItemsEndGap3">
              <AppStyled as="div" layout="minW48Flex1">
                <Pick
                  id="new_output_role"
                  label="New output role"
                  value={newOutputRole}
                  options={Object.entries(OUTPUT_ROLES).map(([value, label]) =>
                    option(value, label)
                  )}
                  onChange={(value) => setNewOutputRole(value as OutputRole)}
                />
              </AppStyled>
              <Button
                type="button"
                disabled={!canAddActuator || outputDevices.length === 0}
                onClick={addActuator}
              >
                Add output
              </Button>
            </AppStyled>
          )}
        </AppStyled>
      </Card>
    </>
  )
}
