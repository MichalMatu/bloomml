import { useState } from "react"
import { Pencil, Sun, Moon } from "lucide-react"
import { AppFormField, AppStyled, AppStack } from "@/components/app-chrome"
import {
  Card,
  CardDescription,
  CardHeader,
  CardTitle,
  CardAction,
  CardContent,
} from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import { Button } from "@/components/ui/button"
import {
  Sheet,
  SheetContent,
  SheetHeader,
  SheetTitle,
  SheetDescription,
  SheetBody,
  SheetFooter,
  SheetTrigger,
} from "@/components/ui/sheet"
import { validateIpoControl } from "@/domain/ipo-profile"
import type { Targets } from "@/domain/ipo-profile"
import {
  patchDraftTarget,
  patchOptionalCo2Target,
  targetSummary,
} from "@/domain/ipo-control-draft"
import type { DraftControl } from "@/domain/ipo-control-draft"
import { Pick } from "./pick"
import { option } from "./select-option"

type TargetProps = {
  control: DraftControl
  updateControl: (patch: Partial<DraftControl>) => void | Promise<boolean>
  updateOptionalCo2?: (period: "day" | "night", value: string) => void
  updateTarget: (
    period: "day" | "night",
    field: keyof Targets,
    value: number | boolean
  ) => void
}

type TargetScope =
  "all" | "temperature" | "humidity" | "light_schedule" | "co2_target"

function TargetFields({
  control,
  updateControl,
  updateTarget,
  updateOptionalCo2,
  scope = "all",
  onlyPeriod,
}: TargetProps & { scope?: TargetScope; onlyPeriod?: "day" | "night" }) {
  return (
    <AppStack>
      {(scope === "all" ||
        scope === "humidity" ||
        scope === "light_schedule") && (
        <AppStyled
          as="div"
          layout={scope === "all" ? "gridGap3SmGridCols2" : "spaceY4"}
        >
          {!onlyPeriod && (scope === "all" || scope === "humidity") && (
            <Pick
              id="humidity_mode_v2"
              label="Humidity mode"
              value={control.humidity_mode}
              options={[option("RH", "RH (%)"), option("VPD", "VPD (kPa)")]}
              onChange={(mode) =>
                updateControl({ humidity_mode: mode as "RH" | "VPD" })
              }
            />
          )}
          {onlyPeriod !== "night" &&
            (scope === "all" || scope === "light_schedule") && (
              <AppFormField label="Day starts (hour)" htmlFor="ipo_day">
                <Input
                  id="ipo_day"
                  type="number"
                  min={0}
                  max={23}
                  step={1}
                  value={
                    Number.isFinite(control.schedule.day_start_hour)
                      ? control.schedule.day_start_hour
                      : ""
                  }
                  onChange={(e) =>
                    updateControl({
                      schedule: {
                        ...control.schedule,
                        day_start_hour: e.target.valueAsNumber,
                      },
                    })
                  }
                />
              </AppFormField>
            )}
          {onlyPeriod !== "day" &&
            (scope === "all" || scope === "light_schedule") && (
              <AppFormField label="Night starts (hour)" htmlFor="ipo_night">
                <Input
                  id="ipo_night"
                  type="number"
                  min={0}
                  max={23}
                  step={1}
                  value={
                    Number.isFinite(control.schedule.night_start_hour)
                      ? control.schedule.night_start_hour
                      : ""
                  }
                  onChange={(e) =>
                    updateControl({
                      schedule: {
                        ...control.schedule,
                        night_start_hour: e.target.valueAsNumber,
                      },
                    })
                  }
                />
              </AppFormField>
            )}
        </AppStyled>
      )}
      {scope !== "light_schedule" && (
        <AppStyled
          as="div"
          layout={
            onlyPeriod || scope !== "all" ? "spaceY4" : "gridGap3MdGridCols2"
          }
        >
          {(["day", "night"] as const)
            .filter((period) => !onlyPeriod || period === onlyPeriod)
            .map((period) => (
              <AppStyled
                key={period}
                as="div"
                layout="gridGap3RoundedLgBorderP3"
              >
                <AppStyled as="p" layout="fontSemibold">
                  {period === "day" ? "Day" : "Night"}
                </AppStyled>
                {(scope === "all" || scope === "temperature") && (
                  <AppFormField
                    label="Temperature (°C)"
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
                )}
                {(scope === "all" || scope === "humidity") && (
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
                )}
                {scope === "co2_target" && updateOptionalCo2 && (
                  <AppFormField
                    label="CO₂ target (ppm)"
                    htmlFor={"ipo_co2_" + period}
                  >
                    <Input
                      id={"ipo_co2_" + period}
                      type="number"
                      min={400}
                      max={1700}
                      step={50}
                      placeholder="No target"
                      value={
                        control.targets[period].co2_enabled
                          ? (control.targets[period].co2_ppm ?? "")
                          : ""
                      }
                      onChange={(e) =>
                        updateOptionalCo2(period, e.target.value)
                      }
                    />
                  </AppFormField>
                )}
                {scope === "all" && (
                  <Pick
                    id={"ipo_co2_enabled_" + period}
                    label="CO₂ target"
                    value={control.targets[period].co2_enabled ? "on" : "off"}
                    options={[
                      option("off", "No target"),
                      option("on", "Set target"),
                    ]}
                    onChange={(value) =>
                      updateTarget(period, "co2_enabled", value === "on")
                    }
                  />
                )}
                {scope === "all" && control.targets[period].co2_enabled && (
                  <AppFormField
                    label="CO₂ target (ppm)"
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
      )}
    </AppStack>
  )
}
export function ProcessTargetSettings({
  control,
  updateControl,
  scope,
}: Pick<TargetProps, "control" | "updateControl"> & {
  scope: Exclude<TargetScope, "all">
}) {
  const [draft, setDraft] = useState(control)
  const errors = validateIpoControl(draft)
  const changed = JSON.stringify(draft) !== JSON.stringify(control)
  const [saving, setSaving] = useState(false)
  const [failed, setFailed] = useState(false)
  return (
    <AppStack>
      <TargetFields
        scope={scope}
        updateOptionalCo2={(period, value) =>
          setDraft((previous) =>
            patchOptionalCo2Target(previous, period, value)
          )
        }
        control={draft}
        updateControl={(patch) =>
          setDraft((previous) => ({ ...previous, ...patch }))
        }
        updateTarget={(period, field, value) =>
          setDraft((previous) =>
            patchDraftTarget(previous, period, field, value)
          )
        }
      />
      {errors.length > 0 && (
        <p role="alert">Check target ranges and day/night times.</p>
      )}
      {failed && (
        <p role="alert">Save not confirmed. Check controller status.</p>
      )}
      <Button
        disabled={saving || !changed || errors.length > 0}
        onClick={async () => {
          setSaving(true)
          const ok = await updateControl(draft)
          setSaving(false)
          setFailed(ok === false)
        }}
      >
        Save targets
      </Button>
    </AppStack>
  )
}

function ControlEditor({
  control,
  updateControl,
  close,
  period,
}: {
  control: DraftControl
  updateControl: TargetProps["updateControl"]
  close: () => void
  period: "day" | "night"
}) {
  const [draft, setDraft] = useState(control)
  const errors = validateIpoControl(draft)
  return (
    <>
      <SheetBody>
        <TargetFields
          onlyPeriod={period}
          control={draft}
          updateControl={(patch) =>
            setDraft((previous) => ({ ...previous, ...patch }))
          }
          updateTarget={(period, field, value) =>
            setDraft((previous) =>
              patchDraftTarget(previous, period, field, value)
            )
          }
        />
        {errors.length > 0 && (
          <p role="alert">Check target ranges and day/night times.</p>
        )}
      </SheetBody>
      <SheetFooter>
        <Button
          disabled={errors.length > 0}
          onClick={() => {
            updateControl(draft)
            close()
          }}
        >
          Save
        </Button>
      </SheetFooter>
    </>
  )
}

function TargetPeriodCard({
  period,
  control,
  updateControl,
}: Pick<TargetProps, "control" | "updateControl"> & {
  period: "day" | "night"
}) {
  const [open, setOpen] = useState(false)
  const values = targetSummary(control, period)
  const Icon = period === "day" ? Sun : Moon
  const label = period === "day" ? "Day" : "Night"
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>
          <AppStyled layout="flexItemsCenterGap2">
            <Icon size={16} />
            <span>{label}</span>
          </AppStyled>
        </CardTitle>
        <CardAction>
          <Sheet open={open} onOpenChange={setOpen}>
            <SheetTrigger asChild>
              <Button
                variant="ghost"
                size="icon"
                aria-label={
                  "Edit " + label.toLowerCase() + " targets and schedule"
                }
              >
                <Pencil />
              </Button>
            </SheetTrigger>
            <SheetContent>
              <SheetHeader>
                <SheetTitle>{label} settings</SheetTitle>
                <SheetDescription>Draft settings</SheetDescription>
              </SheetHeader>
              {open && (
                <ControlEditor
                  period={period}
                  control={control}
                  updateControl={updateControl}
                  close={() => setOpen(false)}
                />
              )}
            </SheetContent>
          </Sheet>
        </CardAction>
      </CardHeader>
      <CardContent>
        <AppStack gap="sm">
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled as="span" layout="text2xlFontSemibold">
              {values.temperature}
            </AppStyled>
            <AppStyled as="span" layout="textSmFontSemibold">
              {values.humidity}
            </AppStyled>
          </AppStyled>
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled as="span" layout="textXsTextMutedForeground">
              {values.co2}
            </AppStyled>
            <AppStyled as="span" layout="textXsTextMutedForeground">
              {values.starts}
            </AppStyled>
          </AppStyled>
        </AppStack>
      </CardContent>
    </Card>
  )
}

function CompactTargets({
  control,
  updateControl,
}: Pick<TargetProps, "control" | "updateControl">) {
  return (
    <AppStyled layout="gridGap3MdGridCols2">
      <TargetPeriodCard
        period="day"
        control={control}
        updateControl={updateControl}
      />
      <TargetPeriodCard
        period="night"
        control={control}
        updateControl={updateControl}
      />
    </AppStyled>
  )
}

export function IpoTargetsTab(props: TargetProps & { compact?: boolean }) {
  if (props.compact)
    return (
      <CompactTargets
        control={props.control}
        updateControl={props.updateControl}
      />
    )
  return (
    <Card>
      <CardHeader>
        <CardTitle>Targets and schedule</CardTitle>
        <CardDescription>
          Process targets, not relay commands. Changes are saved to the draft
          only.
        </CardDescription>
      </CardHeader>
      <CardContent>
        <TargetFields {...props} />
      </CardContent>
    </Card>
  )
}
