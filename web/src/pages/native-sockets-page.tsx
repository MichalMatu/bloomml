import { useEffect, useRef, useState } from "react"
import {
  AppActionRow,
  AppMutedText,
  AppPage,
  AppPageHeader,
  AppStack,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import { Input } from "@/components/ui/input"
import {
  localRfCommandAvailable,
  requestLocalRfSockets,
  requestSockets,
  socketEvidence,
} from "@/domain/native-sockets"
import type {
  LocalRfInventory,
  NativeSocket,
  SocketAction,
  SocketState,
} from "@/domain/native-sockets"
import { NativeSessionExpired } from "@/domain/native-session"

function SocketCard({
  socket,
  busy,
  run,
  localInventory,
}: {
  socket: NativeSocket
  busy: boolean
  run: (action: SocketAction) => void
  localInventory?: LocalRfInventory
}) {
  const [name, setName] = useState(socket.name)
  const canSwitch = (state: SocketState) =>
    !busy &&
    (localInventory
      ? localRfCommandAvailable(localInventory, socket.id, state)
      : socket.switch_ready)
  return (
    <Card>
      <CardHeader>
        <CardTitle>{socket.name || socket.id}</CardTitle>
        <AppMutedText>
          {socket.transport === "shelly" ? "Shelly" : "433 MHz"} · {socket.id}
        </AppMutedText>
      </CardHeader>
      <CardContent>
        <AppStack>
          <AppMutedText>{socketEvidence(socket)}</AppMutedText>
          {socket.operation === "pending" && (
            <AppMutedText>Command pending · refresh for result</AppMutedText>
          )}
          {socket.operation === "failed" && (
            <AppMutedText>Command failed or state uncertain</AppMutedText>
          )}
          {socket.last_command && (
            <AppMutedText>
              Last command: {socket.last_command.toUpperCase()}
            </AppMutedText>
          )}
          <AppActionRow>
            <Button
              disabled={!canSwitch("on")}
              onClick={() => run({ id: socket.id, action: "set", state: "on" })}
            >
              ON
            </Button>
            <Button
              variant="outline"
              disabled={!canSwitch("off")}
              onClick={() =>
                run({ id: socket.id, action: "set", state: "off" })
              }
            >
              OFF
            </Button>
          </AppActionRow>
          {!localInventory && (
            <form
              onSubmit={(event) => {
                event.preventDefault()
                run({ id: socket.id, action: "rename", name: name.trim() })
              }}
            >
              <AppActionRow>
                <Input
                  aria-label={"Name " + socket.id}
                  placeholder="Socket name"
                  value={name}
                  maxLength={64}
                  disabled={busy}
                  onChange={(event) => setName(event.target.value)}
                />
                <Button
                  type="submit"
                  variant="outline"
                  disabled={
                    busy ||
                    socket.operation === "pending" ||
                    !name.trim() ||
                    name.trim() === socket.name
                  }
                >
                  Save name
                </Button>
              </AppActionRow>
            </form>
          )}
        </AppStack>
      </CardContent>
    </Card>
  )
}

export function NativeSocketsPage({
  onSessionExpired,
}: { onSessionExpired?: () => void } = {}) {
  const [sockets, setSockets] = useState<NativeSocket[] | null>(null)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState(
    "Refresh to read the controller socket inventory."
  )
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
      setMessage(
        action
          ? "Result unavailable. Refresh before sending another command."
          : "Socket API unavailable. Connect to the controller over HTTPS."
      )
    } finally {
      inFlight.current = false
      setBusy(false)
    }
  }

  return (
    <AppPage>
      <AppPageHeader
        title="Sockets"
        description="Switch one socket, identify it, and save its name."
      />
      <AppActionRow>
        <Button
          type="button"
          variant="outline"
          disabled={busy}
          onClick={() => void run()}
        >
          {busy ? "Working…" : "Refresh"}
        </Button>
      </AppActionRow>
      {message && <p role="status">{message}</p>}
      {sockets?.map((socket) => (
        <SocketCard
          key={socket.id + ":" + socket.name}
          socket={socket}
          busy={busy}
          run={(action) => void run(action)}
        />
      ))}
    </AppPage>
  )
}

// Embedded in the existing local Sockets page. This is the explicitly
// admitted lab path, not production authentication or a terminal-free grant.
// Refresh is intentional; no polling or automatic POST retries are added.
export function LocalRfSocketControls({ connected }: { connected: boolean }) {
  const [inventory, setInventory] = useState<LocalRfInventory | null>(null)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState(
    "Manual RF control is locked. Read the current permission."
  )
  const pending = useRef<AbortController | null>(null)
  useEffect(() => () => pending.current?.abort(), [])
  useEffect(() => {
    if (!inventory?.grant) return
    const timeout = setTimeout(() => {
      setInventory((current) => (current ? { ...current, grant: null } : null))
      setMessage(
        "Permission display expired. Refresh before sending a command."
      )
    }, 5000)
    return () => clearTimeout(timeout)
  }, [inventory])

  async function run(action?: SocketAction) {
    if (!connected || pending.current) return
    if (
      action &&
      (action.action !== "set" ||
        !inventory ||
        !localRfCommandAvailable(inventory, action.id, action.state))
    )
      return
    const controller = new AbortController()
    pending.current = controller
    setBusy(true)
    if (action)
      setInventory((current) => (current ? { ...current, grant: null } : null))
    try {
      const next = await requestLocalRfSockets(controller.signal, action)
      if (!controller.signal.aborted) {
        setInventory(action ? { ...next, grant: null } : next)
        setMessage(
          action
            ? "Command accepted for processing. Refresh for transport evidence; socket state is unknown."
            : next.grant
              ? "One exact lab command is available."
              : "No unused command permission."
        )
      }
    } catch {
      if (!controller.signal.aborted) {
        setInventory(null)
        setMessage(
          action
            ? "Result unavailable. Do not retry automatically. Refresh to check evidence."
            : "Manual RF control is locked or unavailable."
        )
      }
    } finally {
      if (!controller.signal.aborted) {
        pending.current = null
        setBusy(false)
      }
    }
  }

  return (
    <AppStack>
      <Card>
        <CardHeader>
          <CardTitle>Manual RF control (lab)</CardTitle>
        </CardHeader>
        <CardContent>
          <AppStack>
            <AppMutedText>
              One command must be approved at the controller. RF transmission is
              not physical relay confirmation.
            </AppMutedText>
            <AppActionRow>
              <Button
                type="button"
                variant="outline"
                disabled={busy || !connected}
                onClick={() => void run()}
              >
                {busy ? "Working…" : "Refresh RF permission"}
              </Button>
            </AppActionRow>
            <p role="status">{message}</p>
          </AppStack>
        </CardContent>
      </Card>
      {inventory?.sockets.map((socket) => (
        <SocketCard
          key={socket.id}
          socket={socket}
          busy={busy || !connected}
          localInventory={inventory}
          run={(action) => void run(action)}
        />
      ))}
    </AppStack>
  )
}
