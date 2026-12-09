import { AppStyled } from "@/components/app-chrome"
import {
  Card,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { TabsContent } from "@/components/ui/tabs"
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
    <TabsContent value="signals">
      <Card>
        <CardHeader>
          <CardTitle>Sygnały</CardTitle>
          <CardDescription>
            Jedna rola może korzystać z kilku czujników. Kolejność: główny →
            rezerwowy. Zgodność jednostek i kanałów jest obowiązkowa. SCD41 T/RH
            jest dopiero planowanym fallbackiem w firmware.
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
            const choices = [option("none", "Brak źródła"), ...possible]
            return (
              <AppStyled key={role} as="div" layout="spaceY3RoundedLgBorderP3">
                <AppStyled as="p" layout="textSmFontMedium">
                  {SIGNAL_ROLES[role].label}
                </AppStyled>
                <AppStyled as="p" layout="textXsTextMutedForeground">
                  Rola: {role} · {SIGNAL_ROLES[role].unit}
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
                            priority === 0 ? "Główny" : "Rezerwowy " + priority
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
    </TabsContent>
  )
}
