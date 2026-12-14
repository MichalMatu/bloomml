import { Pencil } from "lucide-react"
import { navigateNativeAdmin } from "@/lib/routing"
import { AppStack, AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Switch } from "@/components/ui/switch"
import type { Process } from "@/domain/ipo-profile"
import {
  Card,
  CardAction,
  CardContent,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import {
  Sheet,
  SheetContent,
  SheetHeader,
  SheetTitle,
  SheetDescription,
  SheetBody,
  SheetTrigger,
} from "@/components/ui/sheet"
import { ProcessTargetSettings } from "@/components/ipo-editor/targets-tab"
import { targetSummary } from "@/domain/ipo-control-draft"
import type { DraftControl } from "@/domain/ipo-control-draft"
import type { dashboardSummary } from "@/domain/native-overview"

type Props = {
  control: DraftControl
  updateControl: (patch: Partial<DraftControl>) => void
}
type Scope = "temperature" | "humidity" | "co2_target" | "light_schedule"

function TargetEdit({
  label,
  scope,
  control,
  updateControl,
}: Props & { label: string; scope: Scope }) {
  return (
    <Sheet>
      <SheetTrigger asChild>
        <Button
          type="button"
          variant="ghost"
          size="icon"
          aria-label={"Edit " + label}
        >
          <Pencil />
        </Button>
      </SheetTrigger>
      <SheetContent>
        <SheetHeader>
          <SheetTitle>{label}</SheetTitle>
          <SheetDescription>
            Browser draft only. The controller is unchanged.
          </SheetDescription>
        </SheetHeader>
        <SheetBody>
          <ProcessTargetSettings
            scope={scope}
            control={control}
            updateControl={updateControl}
          />
        </SheetBody>
      </SheetContent>
    </Sheet>
  )
}

function ClimateTargetCard({
  label,
  scope,
  reading,
  active,
  goal,
  day,
  night,
  ...editor
}: Props & {
  label: string
  scope: Scope
  reading?: string
  active?: string
  goal?: { enabled: boolean; change: (enabled: boolean) => void }
  day: string
  night: string
}) {
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>{label}</CardTitle>
        <CardAction>
          <TargetEdit {...editor} label={label} scope={scope} />
        </CardAction>
      </CardHeader>
      <CardContent>
        <AppStack gap="sm">
          {reading && (
            <AppStyled as="p" layout="text2xlFontSemibold">
              {reading}
            </AppStyled>
          )}
          {active && (
            <AppStyled as="p" layout="textSmFontSemibold">
              Active · {active}
            </AppStyled>
          )}
          {goal && (
            <AppStyled layout="flexItemsCenterJustifyBetween">
              <span>Enable target · draft</span>
              <Switch
                aria-label={"Enable " + label + " target"}
                checked={goal.enabled}
                onCheckedChange={goal.change}
              />
            </AppStyled>
          )}
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <span>Day · {day}</span>
            <span>Night · {night}</span>
          </AppStyled>
        </AppStack>
      </CardContent>
    </Card>
  )
}

export function NativeClimateTargets({
  values,
  processes,
  changeProcess,
  ...editor
}: Props & {
  values: ReturnType<typeof dashboardSummary>
  processes: readonly Process[]
  changeProcess: (id: string, patch: Partial<Process>) => void
}) {
  const goal = (kind: "temperature" | "humidity") => {
    const matches = processes.filter((p) => p.kind === kind)
    if (matches.length !== 1) return undefined
    const process = matches[0]
    return {
      enabled: process.enabled,
      change: (enabled: boolean) => changeProcess(process.id, { enabled }),
    }
  }
  const { control } = editor
  const day = targetSummary(control, "day")
  const night = targetSummary(control, "night")
  const showCO2 =
    values.co2 !== "Unavailable" ||
    control.targets.day.co2_enabled ||
    control.targets.night.co2_enabled
  return (
    <AppStack>
      <AppStyled layout="flexItemsCenterJustifyBetweenGap3">
        <AppStyled as="p" layout="textXsTextMutedForeground">
          Targets · browser draft
        </AppStyled>
        <Button
          type="button"
          variant="outline"
          onClick={() => navigateNativeAdmin("output")}
        >
          Review &amp; apply
        </Button>
      </AppStyled>
      <AppStyled layout="gridGap3MdGridCols2">
        <ClimateTargetCard
          {...editor}
          label="Temperature"
          scope="temperature"
          reading={values.temperature}
          active={values.activeTemperature}
          goal={goal("temperature")}
          day={day.temperature}
          night={night.temperature}
        />
        <ClimateTargetCard
          {...editor}
          label={control.humidity_mode === "RH" ? "Humidity" : "VPD"}
          scope="humidity"
          goal={goal("humidity")}
          reading={
            control.humidity_mode === "RH" ? values.humidity : values.vpd
          }
          day={day.humidity}
          night={night.humidity}
        />
        {showCO2 && (
          <ClimateTargetCard
            {...editor}
            label="CO₂"
            scope="co2_target"
            reading={values.co2}
            day={day.co2}
            night={night.co2}
          />
        )}
        <ClimateTargetCard
          {...editor}
          label="Day / night"
          scope="light_schedule"
          day={day.starts}
          night={night.starts}
        />
      </AppStyled>
      {!showCO2 && (
        <AppStyled layout="flexItemsCenterJustifyBetween">
          <span>CO₂ target</span>
          <TargetEdit {...editor} label="CO₂ target" scope="co2_target" />
        </AppStyled>
      )}
    </AppStack>
  )
}
