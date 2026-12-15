import type { StatusSection } from "@/domain/native-status-view"
import { matchRfOutputSection } from "@/domain/native-status-view"
import { matchOwnerEndpoint } from "@/domain/native-owner-profile"
import type {
  OwnerContext,
  OwnerEndpoint,
  OwnerAction,
} from "@/domain/native-owner-profile"
import { useState } from "react"
import { Plug, Pencil, Plus, Trash2 } from "lucide-react"
import {
  AppNavbarActions,
  AppActionRow,
  AppFormField,
  AppStack,
  AppStyled,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Switch } from "@/components/ui/switch"
import {
  Card,
  CardHeader,
  CardTitle,
  CardAction,
  CardContent,
} from "@/components/ui/card"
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
import { DRIVER_CATALOG, OUTPUT_ROLES } from "@/domain/ipo-catalog"
import type { DriverId, OutputRole } from "@/domain/ipo-catalog"
import {
  createIpoDevice,
  MAX_IPO_DEVICES,
  MAX_IPO_ACTUATORS,
} from "@/domain/ipo-profile"
import type { Device, IpoProfileV2 } from "@/domain/ipo-profile"
import {
  draftOutputDevices,
  outputDrivers,
  outputMinSeconds,
} from "@/domain/ipo-output-settings"
import type { OutputSettings } from "@/domain/ipo-output-settings"
import { SensorSelect } from "./sensor-select"
import { availableRfPresets } from "@/domain/native-rf-presets"
import { RfAddressFields, ShellyAddressFields } from "./output-address-fields"

type Save = (id: string | null, settings: OutputSettings) => string | null
type Props = {
  profile: IpoProfileV2
  save: Save
  remove: (id: string) => void
  meters?: readonly StatusSection[]
  controllerSections?: readonly StatusSection[]
  owner?: OwnerContext
  busy: boolean
  command: (endpoint: OwnerEndpoint, action: OwnerAction) => Promise<void>
}

function OutputForm({
  profile,
  device,
  save,
  close,
}: {
  profile: IpoProfileV2
  device?: Device
  save: Save
  close: () => void
}) {
  const mapping = device
    ? profile.actuators.find((a) => a.device_id === device.id)
    : undefined
  const [driver, setDriver] = useState<DriverId>(
    device?.driver ?? "rf433.binary_socket"
  )
  const [name, setName] = useState(
    device?.label ?? DRIVER_CATALOG[driver].label
  )
  const [locator, setLocator] = useState(
    device?.locator ??
      (driver === "rf433.binary_socket"
        ? (availableRfPresets(profile.devices)[0]?.locator ?? "")
        : createIpoDevice("device", driver).locator)
  )
  const [enabled, setEnabled] = useState(device?.enabled ?? true)
  const [role, setRole] = useState<OutputRole>(mapping?.role ?? "exhaust_fan")
  const [minOn, setMinOn] = useState(
    String(mapping ? mapping.min_on_ms / 1000 : outputMinSeconds(role))
  )
  const [minOff, setMinOff] = useState(
    String(mapping ? mapping.min_off_ms / 1000 : outputMinSeconds(role))
  )
  const [error, setError] = useState<string | null>(null)
  const id = device?.id ?? "new-output"
  const multiple =
    device &&
    profile.actuators.filter((a) => a.device_id === device.id).length > 1
  return (
    <>
      <SheetBody>
        <AppStack>
          {!device && (
            <AppStack gap="sm">
              <AppStyled as="p" layout="textSmFontMedium">
                Device type
              </AppStyled>
              <SensorSelect
                label="Device type"
                value={driver}
                options={outputDrivers
                  .filter(
                    (d) =>
                      d === "rf433.binary_socket" || d === "shelly.switch_meter"
                  )
                  .map((d) => ({
                    value: d,
                    label: DRIVER_CATALOG[d].label,
                  }))}
                change={(value) => {
                  const next = value as DriverId
                  setDriver(next)
                  setName(DRIVER_CATALOG[next].label)
                  setLocator(
                    next === "shelly.switch_meter"
                      ? ""
                      : next === "rf433.binary_socket"
                        ? (availableRfPresets(profile.devices)[0]?.locator ??
                          "")
                        : createIpoDevice("device", next).locator
                  )
                }}
              />
            </AppStack>
          )}
          <AppFormField label="Name" htmlFor={id + "-label"}>
            <Input
              id={id + "-label"}
              maxLength={80}
              value={name}
              onChange={(e) => setName(e.target.value)}
            />
          </AppFormField>
          {driver === "rf433.binary_socket" ? (
            <RfAddressFields
              key={driver}
              id={id}
              device={device}
              devices={profile.devices}
              locator={locator}
              change={setLocator}
            />
          ) : driver === "shelly.switch_meter" ? (
            <ShellyAddressFields
              key={driver}
              id={id}
              devices={profile.devices}
              locator={locator}
              change={setLocator}
            />
          ) : (
            <AppFormField label="Address" htmlFor={id + "-locator"}>
              <Input
                id={id + "-locator"}
                value={locator}
                onChange={(e) => setLocator(e.target.value)}
              />
            </AppFormField>
          )}
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <label htmlFor={id + "-enabled"}>Enabled</label>
            <Switch
              id={id + "-enabled"}
              checked={enabled}
              onCheckedChange={setEnabled}
            />
          </AppStyled>
          <AppStack gap="sm">
            <AppStyled as="p" layout="textSmFontMedium">
              Role
            </AppStyled>
            <SensorSelect
              label="Output role"
              value={role}
              options={Object.entries(OUTPUT_ROLES).map(([value, label]) => ({
                value,
                label,
              }))}
              change={(value) => {
                const next = value as OutputRole
                setRole(next)
                if (!mapping) {
                  setMinOn(String(outputMinSeconds(next)))
                  setMinOff(String(outputMinSeconds(next)))
                }
              }}
            />
          </AppStack>
          <AppStyled layout="gridGap3SmGridCols2">
            <AppFormField label="Minimum ON (s)" htmlFor={id + "-on"}>
              <Input
                id={id + "-on"}
                type="number"
                min={0}
                max={3600}
                step="any"
                value={minOn}
                onChange={(e) => setMinOn(e.target.value)}
              />
            </AppFormField>
            <AppFormField label="Minimum OFF (s)" htmlFor={id + "-off"}>
              <Input
                id={id + "-off"}
                type="number"
                min={0}
                max={3600}
                step="any"
                value={minOff}
                onChange={(e) => setMinOff(e.target.value)}
              />
            </AppFormField>
          </AppStyled>
          <AppStyled as="p" layout="textXsTextMutedForeground">
            Fail-safe OFF
          </AppStyled>
          {multiple && (
            <p role="alert">This device has multiple output mappings.</p>
          )}
          {error && <p role="alert">{error}</p>}
        </AppStack>
      </SheetBody>
      <SheetFooter>
        <Button
          disabled={
            !name.trim() ||
            !locator.trim() ||
            !minOn.trim() ||
            !minOff.trim() ||
            multiple
          }
          onClick={() => {
            const message = save(device?.id ?? null, {
              driver,
              label: name,
              locator,
              enabled,
              role,
              minOn: Number(minOn),
              minOff: Number(minOff),
            })
            if (message) setError(message)
            else close()
          }}
        >
          {device ? "Done" : "Add output"}
        </Button>
      </SheetFooter>
    </>
  )
}
function OutputSheet({
  profile,
  device,
  save,
}: {
  profile: IpoProfileV2
  device?: Device
  save: Save
}) {
  const [open, setOpen] = useState(false)
  return (
    <Sheet open={open} onOpenChange={setOpen}>
      <SheetTrigger asChild>
        {device ? (
          <Button
            variant="ghost"
            size="icon"
            aria-label={"Edit " + device.label}
          >
            <Pencil />
          </Button>
        ) : (
          <Button
            disabled={
              profile.devices.length >= MAX_IPO_DEVICES ||
              profile.actuators.length >= MAX_IPO_ACTUATORS
            }
          >
            <Plus />
            Add output
          </Button>
        )}
      </SheetTrigger>
      <SheetContent>
        <SheetHeader>
          <SheetTitle>{device ? "Edit output" : "Add output"}</SheetTitle>
          <SheetDescription>
            Save the configuration to apply changes.
          </SheetDescription>
        </SheetHeader>
        {open && (
          <OutputForm
            profile={profile}
            device={device}
            save={save}
            close={() => setOpen(false)}
          />
        )}
      </SheetContent>
    </Sheet>
  )
}
function OutputCard({
  device,
  profile,
  save,
  remove,
  meters = [],
  controllerSections = [],
  owner,
  busy,
  command,
}: { device: Device } & Props) {
  const mappings = profile.actuators.filter((a) => a.device_id === device.id)
  const rf = matchRfOutputSection(controllerSections, device, mappings)
  const endpoint = matchOwnerEndpoint(owner, device, mappings)
  const meter =
    device.enabled && device.driver === "shelly.switch_meter"
      ? meters.find((m) => m.shellyLocator === device.locator)
      : undefined
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>
          <AppStyled layout="flexItemsCenterGap2">
            <Plug size={16} />
            <span>{device.label}</span>
          </AppStyled>
        </CardTitle>
        <CardAction>
          <AppStyled layout="flexItemsCenterGap2">
            <OutputSheet profile={profile} device={device} save={save} />
            <AlertDialog>
              <AlertDialogTrigger asChild>
                <Button
                  variant="ghost"
                  size="icon"
                  aria-label={"Remove " + device.label}
                >
                  <Trash2 />
                </Button>
              </AlertDialogTrigger>
              <AlertDialogContent>
                <AlertDialogHeader>
                  <AlertDialogTitle>Remove output?</AlertDialogTitle>
                  <AlertDialogDescription>
                    Save the configuration to apply removal.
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
      <CardContent>
        <AppStack gap="sm">
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled as="span" layout="textSmFontSemibold">
              {mappings.map((a) => OUTPUT_ROLES[a.role]).join(", ") ||
                "Unassigned"}
            </AppStyled>
            <AppStyled as="span" layout="textSmFontSemibold">
              {device.enabled ? "Enabled" : "Disabled"}
            </AppStyled>
          </AppStyled>
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled as="span" layout="textXsTextMutedForeground">
              {device.locator}
            </AppStyled>
          </AppStyled>
          {endpoint?.admitted && (
            <AppActionRow>
              {(["off", "auto", "on"] as const).map((action) => (
                <Button
                  key={action}
                  type="button"
                  disabled={busy}
                  variant={
                    (endpoint.manual
                      ? endpoint.requested_on
                        ? "on"
                        : "off"
                      : "auto") === action
                      ? "default"
                      : "outline"
                  }
                  onClick={() => void command(endpoint, action)}
                >
                  {action.toUpperCase()}
                </Button>
              ))}
            </AppActionRow>
          )}
          {rf && (
            <dl>
              {rf.rows
                .filter(
                  (r) =>
                    [
                      "Control mode",
                      "Manual intent",
                      "Last command",
                      "Physical readback",
                    ].includes(r.label) && r.value !== "Unavailable"
                )
                .map((r) => (
                  <AppStyled
                    key={r.label}
                    layout="flexItemsCenterJustifyBetweenGap3"
                  >
                    <dt>{r.label}</dt>
                    <dd>{r.value}</dd>
                  </AppStyled>
                ))}
            </dl>
          )}
          {meter && (
            <dl>
              {meter.rows
                .filter(
                  (r) => r.label !== "Read status" && r.value !== "Unavailable"
                )
                .map((r) => (
                  <AppStyled
                    key={r.label}
                    layout="flexItemsCenterJustifyBetweenGap3"
                  >
                    <dt>{r.label}</dt>
                    <dd>{r.value}</dd>
                  </AppStyled>
                ))}
            </dl>
          )}
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled as="span" layout="textXsTextMutedForeground">
              {mappings.length === 1
                ? "ON / OFF min. " +
                  mappings[0].min_on_ms / 1000 +
                  " / " +
                  mappings[0].min_off_ms / 1000 +
                  " s"
                : "Fail-safe OFF"}
            </AppStyled>
          </AppStyled>
        </AppStack>
      </CardContent>
    </Card>
  )
}
export function NativeOutputCards(props: Props) {
  const devices = draftOutputDevices(props.profile)
  return (
    <AppStack>
      <AppNavbarActions page="output">
        <OutputSheet profile={props.profile} save={props.save} />
      </AppNavbarActions>
      <AppStyled layout="gridGap3MdGridCols2">
        {devices.map((device) => (
          <OutputCard key={device.id} device={device} {...props} />
        ))}
      </AppStyled>
      {!devices.length && <p>No outputs configured.</p>}
    </AppStack>
  )
}
