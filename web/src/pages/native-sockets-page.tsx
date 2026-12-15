import { useEffect, useRef, useState } from "react"
import { AppActionRow, AppMutedText, AppStack } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import {
  localRfCommandAvailable,
  requestLocalRfSockets,
  socketEvidence,
} from "@/domain/native-sockets"
import type {
  LocalRfInventory,
  NativeSocket,
  SocketAction,
  SocketState,
} from "@/domain/native-sockets"

function SocketCard({
  socket,
  busy,
  run,
  localInventory,
}: {
  socket: NativeSocket
  busy: boolean
  run: (action: SocketAction) => void
  localInventory: LocalRfInventory
}) {
  const canSwitch = (state: SocketState) =>
    !busy && localRfCommandAvailable(localInventory, socket.id, state)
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
        </AppStack>
      </CardContent>
    </Card>
  )
}

// The explicitly enabled RF maintenance view.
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
