import { useEffect, useState } from "react"
import { Plus } from "lucide-react"
import { AppNavbarActions, AppStack, AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Sheet,
  SheetContent,
  SheetDescription,
  SheetBody,
  SheetFooter,
  SheetHeader,
  SheetTitle,
  SheetTrigger,
} from "@/components/ui/sheet"
import type { OnboardReadings } from "@/domain/native-onboard-readings"
import {
  BOARD_INPUTS,
  isBoardInput,
  isRuntimeBleInput,
  availableRuntimeBleInputs,
  readBleSensors,
} from "@/domain/native-ble-sensors"
import type {
  BoardInput,
  BleSensor,
  RuntimeBleInput,
  SensorRole,
} from "@/domain/native-ble-sensors"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import { SensorSelect } from "./sensor-select"
import { BoardCard, SensorCard, ConfiguredInputCard } from "./input-device-card"
import { draftInputDevices } from "@/domain/ipo-input-settings"
import type { SaveSensorSettings } from "./sensor-settings-sheet"

type Props = {
  profile: IpoProfileV2
  onboard: OnboardReadings
  add: (
    sensor: RuntimeBleInput,
    role: "inside" | "outside" | "none"
  ) => Promise<boolean>
  addBoard: (input: BoardInput) => Promise<boolean>
  busy: boolean
  assignBoard: (id: string, enabled: boolean) => void
  save: SaveSensorSettings
  remove: (id: string) => void
  assign: (
    id: string,
    role: Exclude<SensorRole, "custom">,
    priority: number
  ) => void
}

export function NativeInputCards({
  profile,
  onboard,
  add,
  addBoard,
  save,
  remove,
  assign,
  assignBoard,
  busy,
}: Props) {
  const [sensors, setSensors] = useState<BleSensor[]>([])
  const [online, setOnline] = useState(false)
  const [open, setOpen] = useState(false)
  const [chosen, setChosen] = useState("")
  const [role, setRole] = useState<"inside" | "outside" | "none">("inside")
  const [error, setError] = useState(false)
  useEffect(() => {
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout>
    async function refresh() {
      if (controller.signal.aborted) return
      try {
        const result = await readBleSensors(controller.signal)
        if (!controller.signal.aborted) {
          setSensors(result)
          setOnline(true)
        }
      } catch {
        if (!controller.signal.aborted) {
          setSensors([])
          setOnline(false)
        }
      } finally {
        if (!controller.signal.aborted) timer = setTimeout(refresh, 5000)
      }
    }
    void refresh()
    return () => {
      controller.abort()
      clearTimeout(timer)
    }
  }, [])
  const devices = draftInputDevices(profile)
  const current = online ? sensors : []
  const available = availableRuntimeBleInputs(profile, current)
  const selected = available.find((s) => s.locator === chosen)
  const boardAvailable = BOARD_INPUTS.filter(
    (d) =>
      !profile.devices.some(
        (existing) => existing.locator.toLowerCase() === d.locator.toLowerCase()
      )
  )
  const selectedBoard = boardAvailable.find((d) => d.locator === chosen)
  return (
    <AppStack>
      <AppNavbarActions page="input">
        <Sheet
          open={open}
          onOpenChange={(next) => {
            setOpen(next)
            if (next) {
              setChosen("")
              setRole("inside")
              setError(false)
            }
          }}
        >
          <SheetTrigger asChild>
            <Button disabled={busy || profile.devices.length >= 24}>
              <Plus /> Add sensor
            </Button>
          </SheetTrigger>
          <SheetContent>
            <SheetHeader>
              <SheetTitle>Add sensor</SheetTitle>
              <SheetDescription>
                Choose a Bluetooth or onboard sensor.
              </SheetDescription>
            </SheetHeader>
            <SheetBody>
              <AppStyled layout="spaceY4">
                <AppStyled as="p" layout="textSmFontMedium">
                  Bluetooth
                </AppStyled>
                <SensorSelect
                  label="Discovered sensors"
                  value={selected ? chosen : ""}
                  options={available.map((s) => ({
                    value: s.locator,
                    label: s.label + " (runtime source)",
                  }))}
                  change={setChosen}
                  disabled={!available.length}
                />
                {!online && <p role="status">Discovery unavailable.</p>}
                {online && !available.length && (
                  <p role="status">No additional sensors found.</p>
                )}
                <AppStyled as="p" layout="textSmFontMedium">
                  Onboard
                </AppStyled>
                <SensorSelect
                  label="Onboard sensors"
                  value={selectedBoard ? chosen : ""}
                  options={boardAvailable.map((d) => ({
                    value: d.locator,
                    label: d.label,
                  }))}
                  change={setChosen}
                  disabled={!boardAvailable.length}
                />
                {!boardAvailable.length && <p>All onboard sensors added.</p>}
                {selected && (
                  <SensorSelect
                    label="Role"
                    value={role}
                    options={[
                      { value: "inside", label: "Inside" },
                      { value: "outside", label: "Outside" },
                      { value: "none", label: "Unassigned" },
                    ]}
                    change={(value) => setRole(value as typeof role)}
                  />
                )}
                {error && (
                  <p role="alert">
                    Save not confirmed. Check controller status.
                  </p>
                )}
              </AppStyled>
            </SheetBody>
            <SheetFooter>
              <Button
                disabled={busy || (!selected && !selectedBoard)}
                onClick={async () => {
                  const ok = selected
                    ? await add(selected, role)
                    : selectedBoard
                      ? await addBoard(selectedBoard)
                      : false
                  if (ok) setOpen(false)
                  else setError(true)
                }}
              >
                Add sensor
              </Button>
            </SheetFooter>
          </SheetContent>
        </Sheet>
      </AppNavbarActions>
      <AppStyled layout="gridGap3MdGridCols2">
        {devices.map((device) =>
          isBoardInput(device) ? (
            <BoardCard
              key={device.id}
              device={device}
              profile={profile}
              observation={
                onboard[device.driver === "i2c.scd41" ? "co2" : "clock"]
              }
              save={save}
              remove={remove}
              assignBoard={assignBoard}
            />
          ) : isRuntimeBleInput(device) ? (
            <SensorCard
              key={device.id}
              device={device}
              profile={profile}
              sensors={current}
              save={save}
              remove={remove}
              assign={assign}
            />
          ) : (
            <ConfiguredInputCard
              key={device.id}
              device={device}
              profile={profile}
              save={save}
              remove={remove}
            />
          )
        )}
      </AppStyled>
      {!devices.length && <p>No sensors added.</p>}
    </AppStack>
  )
}
