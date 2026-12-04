import { useRef, useState } from "react"
import { AppActionRow, AppMutedText, AppPage, AppPageHeader, AppStack } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import { requestSockets, socketEvidence } from "@/domain/native-sockets"
import type { NativeSocket, SocketAction } from "@/domain/native-sockets"
import { NativeSessionExpired } from "@/domain/native-session"

function SocketCard({ socket, busy, run }: {
  socket: NativeSocket
  busy: boolean
  run: (action: SocketAction) => void
}) {
  const [name, setName] = useState(socket.name)
  return (
    <Card>
      <CardHeader>
        <CardTitle>{socket.name || socket.id}</CardTitle>
        <AppMutedText>{socket.transport === "shelly" ? "Shelly" : "433 MHz"} · {socket.id}</AppMutedText>
      </CardHeader>
      <CardContent>
        <AppStack>
          <AppMutedText>{socketEvidence(socket)}</AppMutedText>
          {socket.operation === "pending" && <AppMutedText>Command pending · refresh for result</AppMutedText>}
          {socket.operation === "failed" && <AppMutedText>Command failed or state uncertain</AppMutedText>}
          {socket.last_command && <AppMutedText>Last command: {socket.last_command.toUpperCase()}</AppMutedText>}
          <AppActionRow>
            <Button disabled={busy || !socket.switch_ready}
              onClick={() => run({ id: socket.id, action: "set", state: "on" })}>ON</Button>
            <Button variant="outline" disabled={busy || !socket.switch_ready}
              onClick={() => run({ id: socket.id, action: "set", state: "off" })}>OFF</Button>
          </AppActionRow>
          <form onSubmit={event => {
            event.preventDefault()
            run({ id: socket.id, action: "rename", name: name.trim() })
          }}>
            <AppActionRow>
              <Input aria-label={"Name " + socket.id} placeholder="Socket name" value={name}
                maxLength={64} disabled={busy} onChange={event => setName(event.target.value)} />
              <Button type="submit" variant="outline"
                disabled={busy || socket.operation === "pending" || !name.trim() || name.trim() === socket.name}>Save name</Button>
            </AppActionRow>
          </form>
        </AppStack>
      </CardContent>
    </Card>
  )
}

export function NativeSocketsPage({ onSessionExpired }: { onSessionExpired?: () => void } = {}) {
  const [sockets, setSockets] = useState<NativeSocket[] | null>(null)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("Refresh to read the controller socket inventory.")
  const inFlight = useRef(false)

  async function run(action?: SocketAction) {
    if (inFlight.current) return
    inFlight.current = true
    setBusy(true)
    try {
      const inventory = await requestSockets(action)
      setSockets(inventory)
      setMessage(inventory.length ? "" : "No configured sockets.")
    } catch (error) {
      setSockets(null)
      if (error instanceof NativeSessionExpired) onSessionExpired?.()
      setMessage(action
        ? "Result unavailable. Refresh before sending another command."
        : "Socket API unavailable. Connect to the controller over HTTPS.")
    } finally {
      inFlight.current = false
      setBusy(false)
    }
  }

  return (
    <AppPage>
      <AppPageHeader title="Sockets" description="Switch one socket, identify it, and save its name." />
      <AppActionRow>
        <Button type="button" variant="outline" disabled={busy} onClick={() => void run()}>
          {busy ? "Working…" : "Refresh"}
        </Button>
      </AppActionRow>
      {message && <p role="status">{message}</p>}
      {sockets?.map(socket => <SocketCard key={socket.id + ":" + socket.name}
        socket={socket} busy={busy} run={action => void run(action)} />)}
    </AppPage>
  )
}
