import { AppFormField, AppStyled } from "@/components/app-chrome"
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
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import { Switch } from "@/components/ui/switch"
import { TabsContent } from "@/components/ui/tabs"
import { DRIVER_CATALOG } from "@/domain/ipo-catalog"
import type { DriverId } from "@/domain/ipo-catalog"
import { DRIVER_IDS } from "@/domain/ipo-profile"
import type { Device } from "@/domain/ipo-profile"
import { Pick } from "./pick"
import { option } from "./select-option"

export function IpoDevicesTab({
  devices,
  newDriver,
  setNewDriver,
  canAddDevice,
  addDevice,
  changeDevice,
  deviceIsUsed,
  removeDevice,
}: {
  devices: readonly Device[]
  newDriver: DriverId
  setNewDriver: (driver: DriverId) => void
  canAddDevice: boolean
  addDevice: () => void
  changeDevice: (id: string, patch: Partial<Device>) => void
  deviceIsUsed: (id: string) => boolean
  removeDevice: (id: string) => void
}) {
  return (
    <TabsContent value="devices">
      <Card>
        <CardHeader>
          <CardTitle>Urządzenia</CardTitle>
          <CardDescription>
            Dowolne instancje z katalogu driverów, każde z własnym ID, adresem i
            kanałami. „Driver obecny” nie oznacza obsługi dynamicznego profilu w
            ESP32.
          </CardDescription>
        </CardHeader>
        <AppStyled as="CardContent" layout="spaceY4">
          <AppStyled as="div" layout="gridGap3LgGridCols2">
            {devices.map((d) => {
              const driver = DRIVER_CATALOG[d.driver]
              const mode = driver.channels.some((c) => c.direction === "input")
                ? "INPUT"
                : "OUTPUT"
              return (
                <AppStyled
                  key={d.id}
                  as="div"
                  layout="spaceY3RoundedLgBorderP3"
                >
                  <AppStyled
                    as="div"
                    layout="flexItemsCenterJustifyBetweenGap2"
                  >
                    <AppStyled as="div" layout="flexItemsCenterGap2">
                      <Badge variant="outline">{mode}</Badge>
                      <AppStyled as="span" layout="textXsTextMutedForeground">
                        {d.id}
                      </AppStyled>
                    </AppStyled>
                    <AppStyled as="div" layout="flexItemsCenterGap2">
                      <Switch
                        aria-label={"Aktywne: " + d.id}
                        checked={d.enabled}
                        onCheckedChange={(checked) =>
                          changeDevice(d.id, { enabled: checked })
                        }
                      />
                      {deviceIsUsed(d.id) ? (
                        <AlertDialog>
                          <AlertDialogTrigger asChild>
                            <Button type="button" variant="ghost">
                              Usuń
                            </Button>
                          </AlertDialogTrigger>
                          <AlertDialogContent>
                            <AlertDialogHeader>
                              <AlertDialogTitle>
                                Usunąć urządzenie?
                              </AlertDialogTitle>
                              <AlertDialogDescription>
                                {d.label} · Usunięcie obejmie zależne powiązania
                                sygnałów, wyjść i procesów wyłącznie w szkicu.
                              </AlertDialogDescription>
                            </AlertDialogHeader>
                            <AlertDialogFooter>
                              <AlertDialogCancel>Anuluj</AlertDialogCancel>
                              <AlertDialogAction
                                onClick={() => removeDevice(d.id)}
                              >
                                Usuń urządzenie
                              </AlertDialogAction>
                            </AlertDialogFooter>
                          </AlertDialogContent>
                        </AlertDialog>
                      ) : (
                        <Button
                          type="button"
                          variant="ghost"
                          onClick={() => removeDevice(d.id)}
                        >
                          Usuń
                        </Button>
                      )}
                    </AppStyled>
                  </AppStyled>
                  <AppStyled as="p" layout="textSmFontMedium">
                    {driver.label} ·{" "}
                    {driver.status === "proposed"
                      ? "driver planowany"
                      : "driver w firmware"}
                  </AppStyled>
                  <AppStyled as="div" layout="gridGap3SmGridCols2">
                    <AppFormField label="Nazwa" htmlFor={d.id + "_label"}>
                      <Input
                        id={d.id + "_label"}
                        value={d.label}
                        onChange={(e) =>
                          changeDevice(d.id, { label: e.target.value })
                        }
                      />
                    </AppFormField>
                    <AppFormField
                      label="Adres / identyfikator"
                      htmlFor={d.id + "_locator"}
                    >
                      <Input
                        id={d.id + "_locator"}
                        value={d.locator}
                        onChange={(e) =>
                          changeDevice(d.id, { locator: e.target.value })
                        }
                      />
                    </AppFormField>
                  </AppStyled>
                  <AppStyled as="p" layout="textXsTextMutedForeground">
                    Kanały:{" "}
                    {driver.channels
                      .map((c) => c.id + " [" + c.unit + "]")
                      .join(", ")}
                  </AppStyled>
                </AppStyled>
              )
            })}
          </AppStyled>
          <AppStyled as="div" layout="flexFlexWrapItemsEndGap3">
            <AppStyled as="div" layout="minW64Flex1">
              <Pick
                id="add_driver"
                label="Nowe urządzenie · typ drivera"
                value={newDriver}
                onChange={(v) => setNewDriver(v as DriverId)}
                options={DRIVER_IDS.map((id) =>
                  option(
                    id,
                    DRIVER_CATALOG[id].label +
                      (DRIVER_CATALOG[id].status === "proposed"
                        ? " · planowany"
                        : "")
                  )
                )}
              />
            </AppStyled>
            <Button type="button" disabled={!canAddDevice} onClick={addDevice}>
              Dodaj urządzenie
            </Button>
          </AppStyled>
        </AppStyled>
      </Card>
    </TabsContent>
  )
}
