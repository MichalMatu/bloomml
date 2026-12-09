import { AppFormField, AppStyled } from "@/components/app-chrome"
import {
  Card,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import { TabsContent } from "@/components/ui/tabs"
import type { IpoProfileV2, Targets } from "@/domain/ipo-profile"
import { Pick } from "./pick"
import { option } from "./select-option"

export function IpoTargetsTab({
  profileId,
  control,
  changeProfileId,
  updateControl,
  updateTarget,
}: {
  profileId: string
  control: IpoProfileV2["control"]
  changeProfileId: (id: string) => void
  updateControl: (patch: Partial<IpoProfileV2["control"]>) => void
  updateTarget: (
    period: "day" | "night",
    field: keyof Targets,
    value: number | boolean
  ) => void
}) {
  return (
    <TabsContent value="targets">
      <Card>
        <CardHeader>
          <CardTitle>Cele i harmonogram</CardTitle>
          <CardDescription>
            Nastawy procesu, nie komendy dla przekaźników. VPD liczymy z T/RH.
            CO₂ jest obecnie monitorowany, bez aktywnego dozowania;
            zabezpieczenia termiczne lampy są nieedytowalne.
          </CardDescription>
        </CardHeader>
        <AppStyled as="CardContent" layout="spaceY4">
          <AppStyled as="div" layout="gridGap3MdGridCols4">
            <AppFormField label="Profil ID" htmlFor="ipo_profile_id">
              <Input
                id="ipo_profile_id"
                value={profileId}
                onChange={(e) => changeProfileId(e.target.value)}
              />
            </AppFormField>
            <Pick
              id="humidity_mode_v2"
              label="Tryb wilgotności"
              value={control.humidity_mode}
              options={[option("RH", "RH (%)"), option("VPD", "VPD (kPa)")]}
              onChange={(mode) =>
                updateControl({ humidity_mode: mode as "RH" | "VPD" })
              }
            />
            <AppFormField label="Początek dnia (godz.)" htmlFor="ipo_day">
              <Input
                id="ipo_day"
                type="number"
                min={0}
                max={23}
                step={1}
                value={control.schedule.day_start_hour}
                onChange={(e) =>
                  updateControl({
                    schedule: {
                      ...control.schedule,
                      day_start_hour: Number(e.target.value),
                    },
                  })
                }
              />
            </AppFormField>
            <AppFormField label="Początek nocy (godz.)" htmlFor="ipo_night">
              <Input
                id="ipo_night"
                type="number"
                min={0}
                max={23}
                step={1}
                value={control.schedule.night_start_hour}
                onChange={(e) =>
                  updateControl({
                    schedule: {
                      ...control.schedule,
                      night_start_hour: Number(e.target.value),
                    },
                  })
                }
              />
            </AppFormField>
          </AppStyled>
          <AppStyled as="div" layout="gridGap3MdGridCols2">
            {(["day", "night"] as const).map((period) => (
              <AppStyled
                key={period}
                as="div"
                layout="gridGap3RoundedLgBorderP3"
              >
                <AppStyled as="p" layout="fontSemibold">
                  {period === "day" ? "Dzień" : "Noc"}
                </AppStyled>
                <AppFormField
                  label="Temperatura (°C)"
                  htmlFor={"ipo_t_" + period}
                >
                  <Input
                    id={"ipo_t_" + period}
                    type="number"
                    min={10}
                    max={40}
                    step={0.5}
                    value={control.targets[period].air_temperature_c}
                    onChange={(e) =>
                      updateTarget(
                        period,
                        "air_temperature_c",
                        Number(e.target.value)
                      )
                    }
                  />
                </AppFormField>
                <AppFormField
                  label={
                    control.humidity_mode === "RH" ? "RH (%)" : "VPD (kPa)"
                  }
                  htmlFor={"ipo_h_" + period}
                >
                  <Input
                    id={"ipo_h_" + period}
                    type="number"
                    min={control.humidity_mode === "RH" ? 20 : 0.2}
                    max={control.humidity_mode === "RH" ? 90 : 3.5}
                    step={control.humidity_mode === "RH" ? 1 : 0.1}
                    value={
                      control.humidity_mode === "RH"
                        ? control.targets[period].relative_humidity_pct
                        : control.targets[period].air_vpd_kpa
                    }
                    onChange={(e) =>
                      updateTarget(
                        period,
                        control.humidity_mode === "RH"
                          ? "relative_humidity_pct"
                          : "air_vpd_kpa",
                        Number(e.target.value)
                      )
                    }
                  />
                </AppFormField>
                <Pick
                  id={"ipo_co2_enabled_" + period}
                  label="Regulacja CO₂"
                  value={control.targets[period].co2_enabled ? "on" : "off"}
                  options={[
                    option("off", "Wyłączona"),
                    option("on", "Włączona"),
                  ]}
                  onChange={(value) =>
                    updateTarget(period, "co2_enabled", value === "on")
                  }
                />
                {control.targets[period].co2_enabled && (
                  <AppFormField
                    label="Cel CO₂ (ppm)"
                    htmlFor={"ipo_co2_" + period}
                  >
                    <Input
                      id={"ipo_co2_" + period}
                      type="number"
                      min={400}
                      max={1700}
                      step={50}
                      value={control.targets[period].co2_ppm ?? 900}
                      onChange={(e) =>
                        updateTarget(period, "co2_ppm", Number(e.target.value))
                      }
                    />
                  </AppFormField>
                )}
              </AppStyled>
            ))}
          </AppStyled>
          <AppStyled as="p" layout="textXsTextMutedForeground">
            Czujniki mają flagi valid/age; brak lub stary odczyt nie oznacza
            zero. Obecne firmware nie realizuje jeszcze przełączania źródeł ani
            nastaw z profilu v2. Lamp safety: trip ≥28°C; recovery ≤26°C przez
            10 min.
          </AppStyled>
        </AppStyled>
      </Card>
    </TabsContent>
  )
}
