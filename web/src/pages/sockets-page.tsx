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
import {
  browserSerial,
  canControl,
  PRIVATE_WIFI_FIRMWARE,
  SocketConsole,
} from "@/lib/socket-console"
import type {
  DeviceIdentity,
  KnownSocket,
  SocketReport,
} from "@/lib/socket-console"

import { SocketNetworkCard } from "./socket-network-card"

const roleName = { fan: "Fan", lamp: "Lamp", humidifier: "Humidifier" }
type Snapshot = { identity: DeviceIdentity; report: SocketReport }

export function SocketsPage() {
  const client = useRef<SocketConsole | null>(null)
  const [connection, setConnection] = useState<SocketConsole | null>(null)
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
      setConnection(null)
      setSockets([])
      setUnloaded(false)
      const current = client.current
      client.current = null
      if (current) await current.close()
      setMessage(error instanceof Error ? error.message : "Connection error.")
    } finally {
      busyRef.current = false
      setBusy(false)
    }
  }

  async function connect() {
    const serial = browserSerial()
    if (!serial)
      throw new Error(
        "Use Chrome or Chromium in a secure context (HTTPS or localhost)."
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
    setConnection(connection)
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
        title="Sockets"
        description="Local USB service controls. Automation is not enabled here."
        actions={
          <AppActionRow>
            <Button
              variant="outline"
              disabled={busy}
              onClick={() => navigate(ROUTES.configurator)}
            >
              Configuration
            </Button>
            {!snapshot ? (
              <Button disabled={busy} onClick={() => void run(connect)}>
                Connect USB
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
                  Refresh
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
                      setConnection(null)
                      setSockets([])
                      setUnloaded(false)
                    })
                  }
                >
                  Disconnect
                </Button>
              </>
            )}
          </AppActionRow>
        }
      />
      <Card>
        <CardHeader>
          <CardTitle>Control mode</CardTitle>
        </CardHeader>
        <CardContent>
          <AppCardBody variant="stack">
            <Badge variant="outline">
              {snapshot ? snapshot.report.mode : "Disconnected"}
            </Badge>
            <AppMutedText>
              {snapshot?.identity.automaticLocked
                ? "Automation locked."
                : "Automation lock not confirmed."}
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
                Manual mode
              </Button>
              <Button
                variant={unloaded ? "secondary" : "outline"}
                disabled={busy || !snapshot || !!report?.identifying}
                onClick={() => setUnloaded(!unloaded)}
                aria-pressed={unloaded}
              >
                {unloaded ? "Loads disconnected" : "Confirm loads disconnected"}
              </Button>
            </AppActionRow>
            <AppMutedText>
              Current qualification is for unloaded sockets only. RF
              transmission does not confirm relay state. If interrupted, inspect
              the socket physically.
            </AppMutedText>
            {message ? <p role="alert">{message}</p> : null}
          </AppCardBody>
        </CardContent>
      </Card>
      {snapshot?.identity.firmware === PRIVATE_WIFI_FIRMWARE &&
      snapshot.identity.automaticLocked &&
      !snapshot.identity.rfReady &&
      connection ? (
        <SocketNetworkCard client={connection} busy={busy} run={run} />
      ) : null}
      <AppStack>
        {sockets.map((socket) => (
          <Card key={socket.endpoint}>
            <CardHeader>
              <CardTitle>
                Socket {socket.endpoint} · {roleName[socket.role]}
              </CardTitle>
            </CardHeader>
            <CardContent>
              <AppCardBody variant="stack">
                <AppMutedText>Physical state: unknown</AppMutedText>
                {report?.rawResult && report.rawEndpoint === socket.endpoint ? (
                  <AppMutedText>
                    Last TX: {report.rawState === 1 ? "ON" : "OFF"} ·{" "}
                    {report.txStatus === 1 && report.txError === 0
                      ? "transmitted"
                      : "failed"}
                  </AppMutedText>
                ) : null}
                {report?.identifyEndpoint === socket.endpoint ? (
                  <AppMutedText>
                    {report.identifying
                      ? "Identification in progress"
                      : report.completed === 8
                        ? "Sequence transmitted"
                        : "Sequence incomplete"}{" "}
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
                    Identify ×4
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
