import { AppStyled } from "@/components/app-chrome"
import {
  Card,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { SIGNAL_ROLES, SIGNAL_ROLE_IDS } from "@/domain/ipo-catalog"
import type { SignalRole } from "@/domain/ipo-catalog"
import { inputChannels } from "@/domain/ipo-profile"
import type { Device, IpoProfileV2 } from "@/domain/ipo-profile"
import { Pick } from "./pick"
import { option } from "./select-option"

const sourceValue = (device_id: string, channel: string) =>
  device_id + "|" + channel

export function IpoSignalsTab({
  signals,
  inputDevices,
  updateSource,
}: {
  signals: IpoProfileV2["signals"]
  inputDevices: readonly Device[]
  updateSource: (role: SignalRole, priority: number, selected: string) => void
}) {
  return (
    <>
      <Card>
        <CardHeader>
          <CardTitle>Measurement sources</CardTitle>
          <CardDescription>
            Each role may have several compatible sources, ordered primary to
            backup. SCD41 T/RH fallback is not yet qualified.
          </CardDescription>
        </CardHeader>
        <AppStyled as="CardContent" layout="gridGap3LgGridCols2">
          {SIGNAL_ROLE_IDS.map((role) => {
            const binding = signals.find((s) => s.role === role)
            const possible = inputDevices.flatMap((device) =>
              inputChannels(device.driver, role).map((channel) =>
                option(
                  sourceValue(device.id, channel),
                  device.label + " · " + channel
                )
              )
            )
            const choices = [option("none", "No source"), ...possible]
            return (
              <AppStyled key={role} as="div" layout="spaceY3RoundedLgBorderP3">
                <AppStyled as="p" layout="textSmFontMedium">
                  {SIGNAL_ROLES[role].label}
                </AppStyled>
                <AppStyled as="p" layout="textXsTextMutedForeground">
                  Role: {role} · {SIGNAL_ROLES[role].unit}
                </AppStyled>
                <AppStyled as="div" layout="gridGap3SmGridCols2">
                  {Array.from(
                    {
                      length: Math.min(
                        4,
                        Math.max(1, (binding?.sources.length ?? 0) + 1)
                      ),
                    },
                    (_, priority) => {
                      const source = binding?.sources[priority]
                      return (
                        <Pick
                          key={priority}
                          id={role + "_source_" + priority}
                          label={
                            priority === 0 ? "Primary" : "Backup " + priority
                          }
                          value={
                            source
                              ? sourceValue(source.device_id, source.channel)
                              : "none"
                          }
                          options={choices}
                          onChange={(value) =>
                            updateSource(role, priority, value)
                          }
                        />
                      )
                    }
                  )}
                </AppStyled>
              </AppStyled>
            )
          })}
        </AppStyled>
      </Card>
    </>
  )
}
