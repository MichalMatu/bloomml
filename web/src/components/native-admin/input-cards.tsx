import { useEffect, useState } from "react"
import { Plus } from "lucide-react"
import { AppNavbarActions, AppStack, AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { NativeStatusCards } from "./status-cards"
import type { StatusSection } from "@/domain/native-status-view"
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
import { readLocalStatusEvidence } from "@/domain/native-local-status"
import { projectOnboardReadings } from "@/domain/native-onboard-readings"
import type { OnboardReadings } from "@/domain/native-onboard-readings"
import {
  BOARD_INPUTS,
  isBoardInput,
  isPhysicalBleInput,
  readBleSensors,
  sensorLocator,
  sensorName,
} from "@/domain/native-ble-sensors"
import type {
  BoardInput,
  BleSensor,
  SensorRole,
} from "@/domain/native-ble-sensors"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import { SensorSelect } from "./sensor-select"
import { BoardCard, SensorCard, ConfiguredInputCard } from "./input-device-card"
import { draftInputDevices } from "@/domain/ipo-input-settings"
import { reading } from "./input-card-values"
import type { SaveSensorSettings } from "./sensor-settings-sheet"

type Props = {
  profile: IpoProfileV2
  controllerSections?: readonly StatusSection[]
  activeProfileEvidence?: string
  live: boolean
  add: (sensor: BleSensor) => void
  addBoard: (input: BoardInput) => void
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
  controllerSections = [],
  activeProfileEvidence,
  live,
  add,
  addBoard,
  save,
  remove,
  assign,
  assignBoard,
}: Props) {
  const [sensors, setSensors] = useState<BleSensor[]>([])
  const [onboard, setOnboard] = useState<OnboardReadings>(() =>
    projectOnboardReadings(null)
  )
  const hasOnboard = profile.devices.some(isBoardInput)
  const [online, setOnline] = useState(false)
  const [open, setOpen] = useState(false)
  const [chosen, setChosen] = useState("")
  useEffect(() => {
    if (!live) return
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout>
    async function refresh() {
      if (hasOnboard) {
        try {
          const status = await readLocalStatusEvidence(controller.signal)
          if (!controller.signal.aborted)
            setOnboard(projectOnboardReadings(status))
        } catch {
          if (!controller.signal.aborted)
            setOnboard(projectOnboardReadings(null))
        }
      }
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
  }, [live, hasOnboard])
  const devices = draftInputDevices(profile)
  const current = live && online ? sensors : []
  const available = current.filter(
    (s) =>
      !profile.devices.some(
        (d) => d.locator.toLowerCase() === sensorLocator(s).toLowerCase()
      )
  )
  const selected = available.find((s) => sensorLocator(s) === chosen)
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
            if (next) setChosen("")
          }}
        >
          <SheetTrigger asChild>
            <Button disabled={profile.devices.length >= 24}>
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
                    value: sensorLocator(s),
                    label:
                      sensorName(s) +
                      " · " +
                      reading(s, "temperature", "°C") +
                      " · " +
                      reading(s, "humidity", "% RH"),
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
              </AppStyled>
            </SheetBody>
            <SheetFooter>
              <Button
                disabled={!selected && !selectedBoard}
                onClick={() => {
                  if (selected) add(selected)
                  else if (selectedBoard) addBoard(selectedBoard)
                  else return
                  setOpen(false)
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
                live
                  ? onboard[device.driver === "i2c.scd41" ? "co2" : "clock"]
                  : projectOnboardReadings(null)[
                      device.driver === "i2c.scd41" ? "co2" : "clock"
                    ]
              }
              save={save}
              remove={remove}
              assignBoard={assignBoard}
            />
          ) : isPhysicalBleInput(device) ? (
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
      {!devices.length && (
        <AppStack>
          {activeProfileEvidence && activeProfileEvidence !== "Unavailable" ? (
            <>
              <AppStyled as="p" layout="textSmTextMutedForeground">
                Active controller inputs · no sensors in the browser draft
              </AppStyled>
              <NativeStatusCards
                sections={controllerSections.filter(
                  (s) =>
                    s.title === "Sensors" &&
                    s.rows.some((r) => r.value !== "Unavailable")
                )}
              />
            </>
          ) : (
            <p>No sensors added.</p>
          )}
        </AppStack>
      )}
    </AppStack>
  )
}
