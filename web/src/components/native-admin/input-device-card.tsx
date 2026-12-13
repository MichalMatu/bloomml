import type { ReactNode } from "react"
import { Bluetooth, Cpu, Trash2 } from "lucide-react"
import { AppStack, AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardAction,
  CardContent,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import {
  AlertDialog,
  AlertDialogAction,
  AlertDialogCancel,
  AlertDialogContent,
  AlertDialogDescription,
  AlertDialogFooter,
  AlertDialogHeader,
  AlertDialogTitle,
  AlertDialogTrigger,
} from "@/components/ui/alert-dialog"
import {
  boardAssignment,
  observedSensor,
  sensorAssignment,
} from "@/domain/native-ble-sensors"
import type { BleSensor, SensorRole } from "@/domain/native-ble-sensors"
import type { Device, IpoProfileV2 } from "@/domain/ipo-profile"
import { formatInputAge } from "@/domain/native-onboard-readings"
import type { OnboardReading } from "@/domain/native-onboard-readings"
import { SensorSelect } from "./sensor-select"
import { SensorSettingsSheet } from "./sensor-settings-sheet"
import { inputPriorities as priorities, reading } from "./input-card-values"
import type { SaveSensorSettings } from "./sensor-settings-sheet"

type Props = {
  profile: IpoProfileV2
  save: SaveSensorSettings
  remove: (id: string) => void
  assignBoard: (id: string, enabled: boolean) => void
  assign: (
    id: string,
    role: Exclude<SensorRole, "custom">,
    priority: number
  ) => void
}

const roles = [
  { value: "none", label: "Unassigned" },
  { value: "inside", label: "Inside" },
  { value: "outside", label: "Outside" },
]
function SensorCardHeader({
  device,
  profile,
  rssi,
  save,
  remove,
}: {
  device: Device
  profile: IpoProfileV2
  rssi?: number | null
  save: SaveSensorSettings
  remove: Props["remove"]
}) {
  const Icon = device.driver.startsWith("ble.") ? Bluetooth : Cpu
  return (
    <CardHeader>
      <CardTitle>
        <AppStyled layout="flexItemsCenterGap2">
          <Icon size={16} />
          <span>{device.label}</span>
        </AppStyled>
      </CardTitle>
      <CardAction>
        <AppStyled layout="flexItemsCenterGap2">
          <SensorSettingsSheet
            device={device}
            profile={profile}
            rssi={rssi}
            save={save}
          />
          <AlertDialog>
            <AlertDialogTrigger asChild>
              <Button
                type="button"
                variant="ghost"
                size="icon"
                aria-label={"Remove " + device.label}
              >
                <Trash2 />
              </Button>
            </AlertDialogTrigger>
            <AlertDialogContent>
              <AlertDialogHeader>
                <AlertDialogTitle>Remove sensor?</AlertDialogTitle>
                <AlertDialogDescription>
                  Removes the sensor and its assignments from the draft.
                </AlertDialogDescription>
              </AlertDialogHeader>
              <AlertDialogFooter>
                <AlertDialogCancel>Cancel</AlertDialogCancel>
                <AlertDialogAction onClick={() => remove(device.id)}>
                  Remove
                </AlertDialogAction>
              </AlertDialogFooter>
            </AlertDialogContent>
          </AlertDialog>
        </AppStyled>
      </CardAction>
    </CardHeader>
  )
}
// Shared visual skeleton: all sensors have the same value, metadata and controls rows.
function InputCardRows({
  reading,
  children,
}: {
  reading: OnboardReading
  children: ReactNode
}) {
  return (
    <CardContent>
      <AppStack gap="sm">
        <AppStyled layout="flexItemsCenterJustifyBetween">
          <AppStyled as="span" layout="text2xlFontSemibold">
            {reading.main}
          </AppStyled>
          <AppStyled as="span" layout="textSmFontSemibold">
            {reading.secondary}
          </AppStyled>
        </AppStyled>
        <AppStyled layout="flexItemsCenterJustifyBetween">
          <AppStyled as="span" layout="textXsTextMutedForeground">
            {reading.metaLeft}
          </AppStyled>
          <AppStyled as="span" layout="textXsTextMutedForeground">
            {reading.metaRight}
          </AppStyled>
        </AppStyled>
        <AppStyled layout="gridGap3SmGridCols2">{children}</AppStyled>
      </AppStack>
    </CardContent>
  )
}

export function DetectedInputCard({
  label,
  observation,
  onAdd,
}: {
  label: string
  observation: OnboardReading
  onAdd: () => void
}) {
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>{label}</CardTitle>
        <CardAction>
          <Button variant="outline" aria-label={"Add " + label} onClick={onAdd}>
            Add
          </Button>
        </CardAction>
      </CardHeader>
      <InputCardRows reading={observation}>
        <AppStyled as="span" layout="textXsTextMutedForeground">
          Detected · not configured
        </AppStyled>
      </InputCardRows>
    </Card>
  )
}

export function SensorCard({
  device,
  profile,
  sensors,
  save,
  remove,
  assign,
}: { device: Device; sensors: BleSensor[] } & Pick<
  Props,
  "profile" | "save" | "remove" | "assign"
>) {
  const current = sensorAssignment(profile, device.id)
  const observed = observedSensor(device, sensors)
  const custom = current.role === "custom"
  return (
    <Card size="sm">
      <SensorCardHeader
        device={device}
        profile={profile}
        rssi={observed?.rssi}
        save={save}
        remove={remove}
      />
      <InputCardRows
        reading={{
          main: reading(observed, "temperature", "°C"),
          secondary: reading(observed, "humidity", "% RH"),
          metaLeft: !device.enabled
            ? "Disabled"
            : observed?.age != null && observed.age >= 30000
              ? "Stale"
              : observed?.battery != null
                ? "Battery " + observed.battery + "%"
                : "",
          metaRight:
            observed?.age != null
              ? "Last valid " + formatInputAge(observed.age)
              : "Unavailable",
        }}
      >
        <SensorSelect
          label={"Role for " + device.label}
          value={current.role}
          options={
            custom ? [...roles, { value: "custom", label: "Custom" }] : roles
          }
          disabled={!device.enabled || custom}
          change={(v) => {
            if (v !== "custom")
              assign(
                device.id,
                v as Exclude<SensorRole, "custom">,
                current.priority
              )
          }}
        />
        <SensorSelect
          label={"Priority for " + device.label}
          value={
            current.role === "none" || custom ? "na" : String(current.priority)
          }
          options={
            current.role === "none" || custom
              ? [{ value: "na", label: "—" }]
              : priorities
          }
          disabled={!device.enabled || current.role === "none" || custom}
          change={(v) => {
            if (current.role === "inside" || current.role === "outside")
              assign(device.id, current.role, Number(v))
          }}
        />
      </InputCardRows>
    </Card>
  )
}

export function BoardCard({
  device,
  profile,
  observation,
  save,
  remove,
  assignBoard,
}: { device: Device; observation: OnboardReading } & Pick<
  Props,
  "profile" | "save" | "remove" | "assignBoard"
>) {
  const assignment = boardAssignment(profile, device.id)
  const source = assignment.priority
  const custom = assignment.role === "custom"
  return (
    <Card size="sm">
      <SensorCardHeader
        device={device}
        profile={profile}
        save={save}
        remove={remove}
      />
      <InputCardRows
        reading={{
          ...observation,
          metaLeft: !device.enabled ? "Disabled" : observation.metaLeft,
        }}
      >
        <SensorSelect
          label={"Role for " + device.label}
          value={assignment.role}
          options={[
            { value: "none", label: "Unassigned" },
            {
              value: "assigned",
              label:
                device.driver === "i2c.scd41" ? "Inside CO₂" : "System clock",
            },
            ...(custom ? [{ value: "custom", label: "Custom" }] : []),
          ]}
          disabled={!device.enabled || custom}
          change={(value) => {
            if (value !== "custom") assignBoard(device.id, value === "assigned")
          }}
        />
        <SensorSelect
          label={"Priority for " + device.label}
          value="fixed"
          options={[
            {
              value: "fixed",
              label:
                source === 0
                  ? "Primary"
                  : source > 0
                    ? "Backup " + source
                    : "—",
            },
          ]}
          change={() => {}}
          disabled
        />
      </InputCardRows>
    </Card>
  )
}

export function ConfiguredInputCard({
  device,
  profile,
  save,
  remove,
}: { device: Device } & Pick<Props, "profile" | "save" | "remove">) {
  const bindings = profile.signals.flatMap((signal) =>
    signal.sources.filter((source) => source.device_id === device.id)
  )
  return (
    <Card size="sm">
      <SensorCardHeader
        device={device}
        profile={profile}
        save={save}
        remove={remove}
      />
      <InputCardRows
        reading={{
          main: "—",
          secondary: "",
          metaLeft: device.enabled ? "Draft" : "Disabled",
          metaRight: "Live data unavailable",
        }}
      >
        <AppStyled as="span" layout="textXsTextMutedForeground">
          {bindings.length}{" "}
          {bindings.length === 1 ? "assignment" : "assignments"}
        </AppStyled>
      </InputCardRows>
    </Card>
  )
}
