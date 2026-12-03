import { useRef, useState } from "react"
import {
  AppActionRow,
  AppCardBody,
  AppMutedText,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import type { SocketConsole } from "@/lib/socket-console"
import {
  isLocalDiagnosticOrigin,
  probeSnapshotLabel,
  type LocalProbeTarget,
} from "@/lib/local-network-diagnostic"

export function SocketNetworkCard({
  client,
  busy,
  run,
}: {
  client: SocketConsole
  busy: boolean
  run: (action: () => Promise<void>) => Promise<void>
}) {
  const ssid = useRef<HTMLInputElement>(null)
  const password = useRef<HTMLInputElement>(null)
  const ip = useRef<HTMLInputElement>(null)
  const mac = useRef<HTMLInputElement>(null)
  const generation = useRef<HTMLInputElement>(null)
  const component = useRef<HTMLInputElement>(null)
  const [wifi, setWifi] = useState<Awaited<
    ReturnType<SocketConsole["wifiStatus"]>
  > | null>(null)
  const [probe, setProbe] = useState<Awaited<
    ReturnType<SocketConsole["shellyStatus"]>
  > | null>(null)
  const [target, setTarget] = useState<LocalProbeTarget | null>(null)
  const localOrigin = isLocalDiagnosticOrigin(window.location)
  async function refresh() {
    setWifi(await client.wifiStatus())
    setProbe(await client.shellyStatus())
  }
  return (
    <Card>
      <CardHeader>
        <CardTitle>Local network diagnostics</CardTitle>
      </CardHeader>
      <CardContent>
        <AppCardBody variant="stack">
          <AppMutedText>
            Read-only diagnostic firmware. Wi-Fi credentials are sent directly
            over USB and are not saved by this app. A fresh controller boot is
            required for one provisioning attempt.
          </AppMutedText>
          <AppMutedText>
            Wi-Fi: {wifi?.ready ? "Connected" : (wifi?.state ?? "Not checked")}
          </AppMutedText>
          {!localOrigin ? (
            <AppMutedText>
              Open the operator-local preview on localhost to enter Wi-Fi
              credentials. Credential input is disabled on this origin.
            </AppMutedText>
          ) : null}
          <label>
            Wi-Fi SSID
            <Input
              ref={ssid}
              autoComplete="off"
              disabled={!localOrigin || busy || wifi?.state !== "idle"}
            />
          </label>
          <label>
            Wi-Fi password
            <Input
              ref={password}
              type="password"
              autoComplete="off"
              disabled={!localOrigin || busy || wifi?.state !== "idle"}
            />
          </label>
          <AppActionRow>
            <Button
              variant="outline"
              disabled={busy}
              onClick={() => void run(refresh)}
            >
              Check status
            </Button>
            <Button
              disabled={!localOrigin || busy || wifi?.state !== "idle"}
              onClick={() =>
                void run(async () => {
                  if (!isLocalDiagnosticOrigin(window.location))
                    throw new Error("Open the operator-local preview first.")
                  const name = ssid.current?.value ?? ""
                  const key = password.current?.value ?? ""
                  if (password.current) password.current.value = ""
                  if (ssid.current) ssid.current.value = ""
                  setWifi(await client.provisionWifi(name, key))
                })
              }
            >
              Connect Wi-Fi
            </Button>
          </AppActionRow>
          <AppMutedText>
            Shelly: one explicitly selected channel per boot. No relay
            switching.
          </AppMutedText>
          <label>
            IPv4 address
            <Input
              ref={ip}
              placeholder="192.168.x.x"
              autoComplete="off"
              disabled={busy || (probe !== null && probe.state !== "idle")}
            />
          </label>
          <label>
            Device MAC
            <Input
              ref={mac}
              placeholder="00:00:00:00:00:00"
              autoComplete="off"
              disabled={busy || (probe !== null && probe.state !== "idle")}
            />
          </label>
          <label>
            Generation
            <Input
              ref={generation}
              type="number"
              defaultValue="3"
              min={3}
              max={4}
              disabled={busy || (probe !== null && probe.state !== "idle")}
            />
          </label>
          <label>
            Channel
            <Input
              ref={component}
              type="number"
              defaultValue="0"
              min={0}
              max={3}
              disabled={busy || (probe !== null && probe.state !== "idle")}
            />
          </label>
          <Button
            variant="outline"
            disabled={busy || !wifi?.ready || probe?.state !== "idle"}
            onClick={() =>
              void run(async () => {
                const selected = {
                  ip: ip.current?.value ?? "",
                  mac: mac.current?.value ?? "",
                  generation: Number(generation.current?.value),
                  component: Number(component.current?.value),
                }
                setTarget(null)
                const result = await client.probeShelly(
                  selected.ip,
                  selected.mac,
                  selected.generation,
                  selected.component
                )
                setTarget(selected)
                setProbe(result)
              })
            }
          >
            Read Shelly channel
          </Button>
          <AppMutedText>
            Last reported snapshot: {probe?.state ?? "Not checked"}.{" "}
            {probe?.available && target
              ? probeSnapshotLabel(target) +
                ". Captured relay: " +
                probe.relay +
                "; power: " +
                (probe.power === null ? "unavailable" : probe.power + " W")
              : probe?.available
                ? probeSnapshotLabel(null) + " Relay and power not attributed."
                : "Relay and power unknown."}{" "}
            Readings can expire or become stale; they are not live physical load
            confirmation. Check status again to refresh availability.
          </AppMutedText>
        </AppCardBody>
      </CardContent>
    </Card>
  )
}
