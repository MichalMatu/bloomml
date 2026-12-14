import type { OwnerEndpoint, OwnerAction } from "@/domain/native-owner-profile"
import { useEffect, useRef, useState } from "react"
import { AppActionRow, AppStack } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import {
  NativeOwnerProfile,
  localOwnerOrigin,
} from "@/domain/native-owner-profile"
import type {
  ProfileOperation,
  ProfileReply,
} from "@/domain/native-owner-profile"

export function ProfileApply({
  profile,
  valid,
}: {
  profile: IpoProfileV2
  valid: boolean
}) {
  const [available, setAvailable] = useState(false)
  const [connected, setConnected] = useState(false)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("")
  const [reply, setReply] = useState<ProfileReply | null>(null)
  const client = useRef<NativeOwnerProfile | null>(null)
  const active = useRef(false)
  const draft = JSON.stringify(profile)
  useEffect(() => {
    if (!localOwnerOrigin(window.location)) return
    const controller = new AbortController()
    void fetch("/api/v1/owner/client", {
      cache: "no-store",
      signal: controller.signal,
      credentials: "omit",
      redirect: "error",
    })
      .then(async (r) => r.ok && (await r.json()).enabled === true)
      .then((v) => {
        if (!controller.signal.aborted) setAvailable(v)
      })
      .catch(() => {})
    return () => {
      controller.abort()
      client.current?.dispose()
      client.current = null
    }
  }, [])
  async function connect(line: string) {
    if (active.current) return
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      client.current = NativeOwnerProfile.connect(line)
      const r = await client.current.request("status")
      setReply(r)
      setConnected(true)
    } catch {
      client.current?.dispose()
      client.current = null
      setConnected(false)
      setMessage("Owner proof rejected or expired.")
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  async function run(op: ProfileOperation) {
    if (active.current || !client.current) return
    const owner = client.current
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      if (op === "apply" || op === "restore") {
        const preview = await owner.request(
          op === "apply" ? "preview" : "restore",
          op === "apply" ? draft : ""
        )
        setReply(preview)
        if (!preview.preview.valid || preview.result !== 1) {
          setMessage("Validation rejected (" + preview.preview.status + ")")
          return
        }
        if (!preview.runtime_quiesced) {
          setMessage("Preparing outputs for Apply…")
          const pause = await owner.request("quiesce")
          setReply(pause)
          if (!pause.operation_accepted) {
            setMessage("Controller could not prepare outputs for Apply.")
            return
          }
          // Await the existing serialized transition; read status only.
          // A timeout never authorizes reconfiguration or retries a write.
          let status = pause
          const deadline = performance.now() + 15000
          while (!status.runtime_quiesced && performance.now() < deadline) {
            await new Promise((resolve) => setTimeout(resolve, 350))
            status = await owner.request("status")
            setReply(status)
          }
          if (!status.runtime_quiesced) {
            setMessage("Outputs not confirmed safe for Apply.")
            return
          }
        }
        const result = await owner.request("apply", "", preview.preview)
        setReply(result)
        if (result.result !== 13 || !result.active.neutral_ram) {
          setMessage("Apply rejected or rolled back (" + result.failure + ")")
          return
        }
        setMessage("Configuration applied · RAM")
        try {
          setReply(await owner.request("status"))
        } catch {
          setMessage("Configuration applied · refresh status")
        }
        return
      }
      const result = await owner.request(op)
      setReply(result)
      if (op === "save")
        setMessage(
          result.result === 14 ? "Configuration saved" : "Save not confirmed"
        )
      else if (op === "quiesce" || op === "resume")
        setMessage(
          result.operation_accepted
            ? "Request accepted"
            : "Request not admitted"
        )
    } catch {
      setMessage("Result unknown or rejected. Read status before retrying.")
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  async function command(endpoint: OwnerEndpoint, action: OwnerAction) {
    if (active.current || !client.current || !reply?.owner) return
    const owner = client.current
    const previous = reply.owner
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      // Read the actual current binding instead of freezing a transient
      // admission bit into a disabled button. Never act on a changed binding,
      // lifecycle or revision, and never retry an ambiguous physical request.
      const current = await owner.request("status")
      setReply(current)
      const context = current.owner
      const fresh = context?.endpoints.find(
        (row) => row.endpoint === endpoint.endpoint
      )
      if (
        !context ||
        !fresh ||
        context.boot_id !== previous.boot_id ||
        context.configuration_generation !==
          previous.configuration_generation ||
        fresh.role !== endpoint.role ||
        fresh.lifecycle_generation !== endpoint.lifecycle_generation ||
        fresh.revision !== endpoint.revision
      ) {
        setMessage("Output changed · choose again")
        return
      }
      setReply(null)
      await owner.output(context, fresh, action)
      setMessage("Intent accepted · physical confirmation is separate")
      setReply(await owner.request("status"))
    } catch {
      setMessage("Result unknown or rejected. Refresh status before retrying.")
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  if (!available)
    return (
      <Card>
        <CardHeader>
          <CardTitle>Controller configuration</CardTitle>
        </CardHeader>
        <CardContent>
          <p>Controller owner control unavailable.</p>
        </CardContent>
      </Card>
    )
  return (
    <Card>
      <CardHeader>
        <CardTitle>Controller configuration</CardTitle>
      </CardHeader>
      <CardContent>
        <AppStack>
          {!connected ? (
            <form
              onSubmit={(event) => {
                event.preventDefault()
                const form = event.currentTarget
                const value = String(new FormData(form).get("proof") ?? "")
                form.reset()
                void connect(value)
              }}
            >
              <AppStack>
                <p>Use only on a trusted local network (HTTP).</p>
                <Input
                  name="proof"
                  type="password"
                  autoComplete="off"
                  aria-label="Owner proof"
                  placeholder="Physical owner proof"
                  required
                  disabled={busy}
                />
                <Button type="submit" disabled={busy}>
                  Connect owner
                </Button>
              </AppStack>
            </form>
          ) : (
            <>
              <AppActionRow>
                <Button
                  disabled={busy || !valid}
                  onClick={() => void run("apply")}
                >
                  Apply
                </Button>
                <Button
                  variant="outline"
                  disabled={busy}
                  onClick={() => void run("status")}
                >
                  Refresh status
                </Button>
              </AppActionRow>
              <AppActionRow>
                <Button
                  variant="outline"
                  disabled={busy}
                  onClick={() => void run("quiesce")}
                >
                  Pause automation
                </Button>
                <Button
                  variant="outline"
                  disabled={busy}
                  onClick={() => void run("resume")}
                >
                  Resume
                </Button>
                <Button
                  variant="outline"
                  disabled={
                    busy ||
                    !reply?.active.neutral_ram ||
                    !reply.runtime_quiesced
                  }
                  onClick={() => void run("save")}
                >
                  Save
                </Button>
                <Button
                  variant="outline"
                  disabled={busy || !reply?.active.stored_generation}
                  onClick={() => void run("restore")}
                >
                  Apply stored
                </Button>
                <Button
                  variant="ghost"
                  disabled={busy}
                  onClick={() => {
                    client.current?.dispose()
                    client.current = null
                    setConnected(false)
                    setReply(null)
                    setMessage("")
                  }}
                >
                  Disconnect
                </Button>
              </AppActionRow>
              {reply?.owner?.endpoints.map((endpoint) => (
                <AppStack key={endpoint.endpoint} gap="sm">
                  <p>
                    {
                      [
                        "Exhaust",
                        "Light",
                        "Humidifier",
                        "Heater",
                        "Cooler",
                        "Dehumidifier",
                        "CO₂ dosing",
                      ][endpoint.role]
                    }{" "}
                    ·{" "}
                    {endpoint.manual
                      ? "Manual intent " +
                        (endpoint.requested_on ? "ON" : "OFF")
                      : "AUTO"}
                  </p>
                  <AppActionRow>
                    <Button
                      variant="outline"
                      disabled={busy}
                      onClick={() => void command(endpoint, "auto")}
                    >
                      AUTO
                    </Button>
                    <Button
                      variant="outline"
                      disabled={busy}
                      onClick={() => void command(endpoint, "off")}
                    >
                      OFF
                    </Button>
                    <Button
                      variant="outline"
                      disabled={busy}
                      onClick={() => void command(endpoint, "on")}
                    >
                      ON
                    </Button>
                  </AppActionRow>
                </AppStack>
              ))}
              {reply && (
                <p>
                  Active generation: {reply.active.generation} · Stored:{" "}
                  {reply.active.stored_generation} ·{" "}
                  {reply.runtime_quiesced ? "Quiesced" : "Not quiesced"}
                </p>
              )}
            </>
          )}
          {busy && <p role="status">Working…</p>}
          {message && <p role="status">{message}</p>}
        </AppStack>
      </CardContent>
    </Card>
  )
}
