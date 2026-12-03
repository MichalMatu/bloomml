import { useEffect, useRef, useState } from "react"
import {
  AppActionRow,
  AppCardBody,
  AppMutedText,
  AppPage,
  AppPageHeader,
  AppStack,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Badge } from "@/components/ui/badge"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import { navigate, ROUTES } from "@/lib/routing"
import { browserSerial, canControl, SocketConsole } from "@/lib/socket-console"
import type {
  DeviceIdentity,
  KnownSocket,
  SocketReport,
} from "@/lib/socket-console"

const roleName = { fan: "Wentylator", lamp: "Lampa", humidifier: "Nawilżacz" }
type Snapshot = { identity: DeviceIdentity; report: SocketReport }

export function SocketsPage() {
  const client = useRef<SocketConsole | null>(null)
  const busyRef = useRef(false)
  const [busy, setBusy] = useState(false)
  const [snapshot, setSnapshot] = useState<Snapshot | null>(null)
  const [sockets, setSockets] = useState<KnownSocket[]>([])
  const [message, setMessage] = useState("")
  const [unloaded, setUnloaded] = useState(false)

  useEffect(
    () => () => {
      const current = client.current
      client.current = null
      if (current) void current.close()
    },
    []
  )

  async function run(action: () => Promise<void>) {
    if (busyRef.current) return
    busyRef.current = true
    setBusy(true)
    setMessage("")
    try {
      await action()
    } catch (error) {
      setSnapshot(null)
      setSockets([])
      setUnloaded(false)
      const current = client.current
      client.current = null
      if (current) await current.close()
      setMessage(error instanceof Error ? error.message : "Błąd połączenia.")
    } finally {
      busyRef.current = false
      setBusy(false)
    }
  }

  async function connect() {
    const serial = browserSerial()
    if (!serial)
      throw new Error(
        "Użyj Chrome/Chromium w bezpiecznym kontekście (HTTPS lub localhost)."
      )
    const port = await serial.requestPort()
    const connection = new SocketConsole(port)
    client.current = connection
    const result = await connection.connect()
    if (client.current !== connection) {
      await connection.close()
      return
    }
    setSnapshot(result)
    setSockets(result.sockets)
  }

  const report = snapshot?.report
  const control =
    !!snapshot &&
    unloaded &&
    !busy &&
    canControl(snapshot.identity, snapshot.report)
  const canEnter =
    !!snapshot &&
    snapshot.identity.rfReady &&
    snapshot.identity.automaticLocked &&
    ["boot-locked", "disabled"].includes(snapshot.report.mode) &&
    !snapshot.report.pending

  return (
    <AppPage>
      <AppPageHeader
        title="Gniazdka"
        description="Sterowanie serwisowe przez USB. Automatyka nie jest tutaj uruchamiana."
        actions={
          <AppActionRow>
            <Button
              variant="outline"
              disabled={busy}
              onClick={() => navigate(ROUTES.configurator)}
            >
              Konfiguracja
            </Button>
            {!snapshot ? (
              <Button disabled={busy} onClick={() => void run(connect)}>
                Połącz USB
              </Button>
            ) : (
              <>
                <Button
                  variant="outline"
                  disabled={busy}
                  onClick={() =>
                    void run(async () => {
                      if (client.current)
                        setSnapshot(await client.current.refresh())
                    })
                  }
                >
                  Odśwież
                </Button>
                <Button
                  variant="ghost"
                  disabled={busy}
                  onClick={() =>
                    void run(async () => {
                      const current = client.current
                      client.current = null
                      if (current) await current.close()
                      setSnapshot(null)
                      setSockets([])
                      setUnloaded(false)
                    })
                  }
                >
                  Rozłącz
                </Button>
              </>
            )}
          </AppActionRow>
        }
      />
      <Card>
        <CardHeader>
          <CardTitle>Tryb sterowania</CardTitle>
        </CardHeader>
        <CardContent>
          <AppCardBody variant="stack">
            <Badge variant="outline">
              {snapshot ? snapshot.report.mode : "Brak połączenia"}
            </Badge>
            <AppMutedText>
              {snapshot?.identity.automaticLocked
                ? "Automatyka zablokowana."
                : "Nie potwierdzono blokady automatyki."}
            </AppMutedText>
            <AppActionRow>
              <Button
                variant="outline"
                disabled={!canEnter || busy || !unloaded}
                onClick={() =>
                  void run(async () => {
                    if (client.current)
                      setSnapshot(await client.current.enterMaintenance())
                  })
                }
              >
                Tryb ręczny
              </Button>
              <Button
                variant={unloaded ? "secondary" : "outline"}
                disabled={busy || !snapshot || !!report?.identifying}
                onClick={() => setUnloaded(!unloaded)}
                aria-pressed={unloaded}
              >
                {unloaded
                  ? "Odbiorniki odłączone"
                  : "Potwierdź odłączenie odbiorników"}
              </Button>
            </AppActionRow>
            <AppMutedText>
              Obecna kwalifikacja dotyczy pustych gniazdek. Przełączenie RF nie
              potwierdza stanu przekaźnika. W razie przerwania sprawdź gniazdko
              fizycznie.
            </AppMutedText>
            {message ? <p role="alert">{message}</p> : null}
          </AppCardBody>
        </CardContent>
      </Card>
      <AppStack>
        {sockets.map((socket) => (
          <Card key={socket.endpoint}>
            <CardHeader>
              <CardTitle>
                Gniazdko {socket.endpoint} · {roleName[socket.role]}
              </CardTitle>
            </CardHeader>
            <CardContent>
              <AppCardBody variant="stack">
                <AppMutedText>Stan fizyczny: nieznany</AppMutedText>
                {report?.rawResult && report.rawEndpoint === socket.endpoint ? (
                  <AppMutedText>
                    Ostatni TX: {report.rawState === 1 ? "ON" : "OFF"} ·{" "}
                    {report.txStatus === 1 && report.txError === 0
                      ? "nadano"
                      : "błąd"}
                  </AppMutedText>
                ) : null}
                {report?.identifyEndpoint === socket.endpoint ? (
                  <AppMutedText>
                    {report.identifying
                      ? "Identyfikacja trwa"
                      : report.completed === 8
                        ? "Sekwencja nadana"
                        : "Sekwencja nieukończona"}{" "}
                    · {report.completed}/8
                  </AppMutedText>
                ) : null}
                <AppActionRow>
                  {(["on", "off"] as const).map((state) => (
                    <Button
                      key={state}
                      variant="outline"
                      disabled={!control}
                      onClick={() =>
                        void run(async () => {
                          if (client.current)
                            setSnapshot(
                              await client.current.set(socket.role, state)
                            )
                        })
                      }
                    >
                      {state.toUpperCase()}
                    </Button>
                  ))}
                  <Button
                    disabled={!control}
                    onClick={() =>
                      void run(async () => {
                        if (client.current)
                          setSnapshot(
                            await client.current.identify(socket.role)
                          )
                      })
                    }
                  >
                    Identyfikuj ×4
                  </Button>
                </AppActionRow>
              </AppCardBody>
            </CardContent>
          </Card>
        ))}
      </AppStack>
    </AppPage>
  )
}
