import { useState } from "react"
import { Pencil } from "lucide-react"
import { AppFormField, AppStack, AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Switch } from "@/components/ui/switch"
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
import { describeInputChannels } from "@/domain/ipo-input-settings"
import type {
  InputChannelAssignment,
  InputSettings,
} from "@/domain/ipo-input-settings"
import type { Device, IpoProfileV2 } from "@/domain/ipo-profile"
import { SIGNAL_ROLES } from "@/domain/ipo-catalog"
import type { SignalRole } from "@/domain/ipo-catalog"
import { SensorSelect } from "./sensor-select"

export type SaveSensorSettings = (
  id: string,
  settings: InputSettings
) => string | null
const channelLabels: Record<string, string> = {
  temperature_c: "Temperature",
  humidity_pct: "Humidity",
  co2_ppm: "CO₂",
  unix_time: "Clock",
  illuminance_lux: "Light",
  moisture_pct: "Soil moisture",
  active_power_w: "Power",
  energy_wh: "Energy",
}
import { inputPriorities } from "./input-card-values"
type EditorProps = {
  device: Device
  profile: IpoProfileV2
  rssi?: number | null
  save: SaveSensorSettings
  close: () => void
}
function SensorSettingsForm({
  device,
  profile,
  rssi,
  save,
  close,
}: EditorProps) {
  const [name, setName] = useState(device.label)
  const [enabled, setEnabled] = useState(device.enabled)
  const [edits, setEdits] = useState<Record<string, InputChannelAssignment>>({})
  const [error, setError] = useState<string | null>(null)
  const channels = describeInputChannels(profile, device.id)
  function change(channel: string, role: SignalRole | null, priority: number) {
    setEdits((previous) => ({
      ...previous,
      [channel]: { channel, role, priority },
    }))
    setError(null)
  }
  return (
    <>
      <SheetBody>
        <AppStack>
          <AppFormField label="Name" htmlFor={device.id + "-name"}>
            <Input
              id={device.id + "-name"}
              maxLength={80}
              value={name}
              onChange={(event) => setName(event.target.value)}
            />
          </AppFormField>
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <label htmlFor={device.id + "-enabled"}>Enabled</label>
            <Switch
              id={device.id + "-enabled"}
              checked={enabled}
              onCheckedChange={setEnabled}
            />
          </AppStyled>
          {device.driver === "i2c.scd41" && (
            <AppStyled as="p" layout="textXsTextMutedForeground">
              Temperature and humidity assignments are draft only. Current API
              does not expose these onboard readings.
            </AppStyled>
          )}
          {channels.map((channel) => {
            const edit = edits[channel.channel]
            const old =
              channel.bindings.length === 1 ? channel.bindings[0] : undefined
            const role = edit
              ? (edit.role ?? "none")
              : channel.bindings.length > 1
                ? "multiple"
                : (old?.role ?? "none")
            const priority = edit?.priority ?? old?.priority ?? 0
            const options = [
              { value: "none", label: "Unassigned" },
              ...channel.compatibleRoles.map((role) => ({
                value: role,
                label: SIGNAL_ROLES[role].label,
              })),
            ]
            if (role === "multiple")
              options.push({ value: "multiple", label: "Multiple" })
            if (
              role !== "none" &&
              role !== "multiple" &&
              !options.some((o) => o.value === role)
            )
              options.push({ value: role, label: "Unsupported (existing)" })
            return (
              <AppStack key={channel.channel} gap="sm">
                <AppStyled as="p" layout="textSmFontMedium">
                  {channelLabels[channel.channel] ?? channel.channel}
                </AppStyled>
                <AppStyled layout="gridGap3SmGridCols2">
                  <SensorSelect
                    label={
                      (channelLabels[channel.channel] ?? channel.channel) +
                      " role"
                    }
                    value={role}
                    options={options}
                    change={(value) => {
                      if (value !== "multiple")
                        change(
                          channel.channel,
                          value === "none" ? null : (value as SignalRole),
                          priority
                        )
                    }}
                  />
                  <SensorSelect
                    label={
                      (channelLabels[channel.channel] ?? channel.channel) +
                      " priority"
                    }
                    value={
                      role === "none" || role === "multiple"
                        ? "na"
                        : String(priority)
                    }
                    options={
                      role === "none" || role === "multiple"
                        ? [{ value: "na", label: "—" }]
                        : inputPriorities
                    }
                    disabled={role === "none" || role === "multiple"}
                    change={(value) =>
                      change(channel.channel, role as SignalRole, Number(value))
                    }
                  />
                </AppStyled>
              </AppStack>
            )
          })}
          {device.locator.startsWith("ble:") && (
            <AppStyled as="p" layout="textXsTextMutedForeground">
              {device.locator.slice(4)}
              {rssi != null ? " · " + rssi + " dBm" : ""}
            </AppStyled>
          )}
          {error && <p role="alert">{error}</p>}
        </AppStack>
      </SheetBody>
      <SheetFooter>
        <Button
          disabled={!name.trim()}
          onClick={() => {
            const message = save(device.id, {
              label: name,
              enabled,
              assignments: Object.values(edits),
            })
            if (message) setError(message)
            else close()
          }}
        >
          Save
        </Button>
      </SheetFooter>
    </>
  )
}
export function SensorSettingsSheet({
  device,
  profile,
  rssi,
  save,
}: Omit<EditorProps, "close">) {
  const [open, setOpen] = useState(false)
  return (
    <Sheet open={open} onOpenChange={setOpen}>
      <SheetTrigger asChild>
        <Button
          type="button"
          variant="ghost"
          size="icon"
          aria-label={"Edit " + device.label}
        >
          <Pencil />
        </Button>
      </SheetTrigger>
      <SheetContent>
        <SheetHeader>
          <SheetTitle>Edit sensor</SheetTitle>
          <SheetDescription>
            Changes are saved to the draft only.
          </SheetDescription>
        </SheetHeader>
        {open && (
          <SensorSettingsForm
            device={device}
            profile={profile}
            rssi={rssi}
            save={save}
            close={() => setOpen(false)}
          />
        )}
      </SheetContent>
    </Sheet>
  )
}
