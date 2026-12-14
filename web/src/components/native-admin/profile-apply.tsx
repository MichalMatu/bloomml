import type { OwnerEndpoint, OwnerAction } from "@/domain/native-owner-profile"
import { useEffect, useRef, useState } from "react"
import { AppActionRow, AppStack } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import {
  NativeOwnerProfile,
  localTrustedOrigin,
} from "@/domain/native-owner-profile"
import type {
  ProfileOperation,
  ProfileReply,
  PreviewToken,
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
  const [prepared, setPrepared] = useState<{
    token: PreviewToken
    draft: string | null
  } | null>(null)
  const client = useRef<NativeOwnerProfile | null>(null)
  const active = useRef(false)
  const draft = JSON.stringify(profile)
  useEffect(() => {
    if (!localTrustedOrigin(window.location) || !crypto.subtle) return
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
    return () => controller.abort()
  }, [])
  async function connect(line: string) {
    if (active.current) return
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      client.current = await NativeOwnerProfile.connect(line)
      const r = await client.current.request("status")
      setReply(r)
      setConnected(true)
    } catch {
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
    if (
      op === "apply" &&
      (!prepared || (prepared.draft !== null && prepared.draft !== draft))
    )
      return
    active.current = true
    setBusy(true)
    setMessage("")
    if (op !== "status") setPrepared(null)
    try {
      const r = await client.current.request(
        op,
        op === "preview" ? draft : "",
        op === "apply" ? prepared!.token : undefined
      )
      setReply(r)
      if (
        (op === "preview" || op === "restore") &&
        r.preview.valid &&
        r.result === 1
      )
        setPrepared({
          token: r.preview,
          draft: op === "preview" ? draft : null,
        })
      if (op === "apply")
        setMessage(
          r.result === 13 && r.active.neutral_ram
            ? "Configuration applied · RAM"
            : "Apply rejected or rolled back"
        )
      else if (op === "save")
        setMessage(
          r.result === 14 ? "Configuration saved" : "Save not confirmed"
        )
      else if (op === "quiesce" || op === "resume")
        setMessage(
          r.operation_accepted
            ? "Request accepted · check status"
            : "Request not admitted"
        )
      else if (op === "preview" || op === "restore")
        setMessage(r.preview.valid ? "Validated" : "Validation rejected")
    } catch {
      setPrepared(null)
      setMessage("Result unknown or rejected. Read status before retrying.")
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  async function command(endpoint: OwnerEndpoint, action: OwnerAction) {
    if (active.current || !client.current || !reply?.owner) return
    active.current = true
    setBusy(true)
    setMessage("")
    setPrepared(null)
    const context = reply.owner
    setReply(null)
    try {
      await client.current.output(context, endpoint, action)
      setMessage("Intent accepted · physical confirmation is separate")
      setReply(await client.current.request("status"))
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
          <p>
            Apply changes from the trusted local admin. This session edits
            drafts only.
          </p>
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
                  onClick={() => void run("preview")}
                >
                  Validate
                </Button>
                <Button
                  disabled={
                    busy ||
                    !prepared ||
                    (prepared.draft !== null && prepared.draft !== draft) ||
                    !reply?.runtime_quiesced
                  }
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
                  Validate stored
                </Button>
                <Button
                  variant="ghost"
                  disabled={busy}
                  onClick={() => {
                    client.current = null
                    setConnected(false)
                    setReply(null)
                    setPrepared(null)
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
                      disabled={busy || !endpoint.admitted}
                      onClick={() => void command(endpoint, "auto")}
                    >
                      AUTO
                    </Button>
                    <Button
                      variant="outline"
                      disabled={busy || !endpoint.admitted}
                      onClick={() => void command(endpoint, "off")}
                    >
                      OFF
                    </Button>
                    <Button
                      variant="outline"
                      disabled={busy || !endpoint.admitted}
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
