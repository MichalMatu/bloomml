import type { OwnerEndpoint, OwnerAction } from "@/domain/native-owner-profile"
import { useEffect, useRef, useState } from "react"
import { AppActionRow, AppStack } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import { readShellyMeters } from "@/domain/native-shelly-meters"
import {
  NativeOwnerProfile,
  localOwnerOrigin,
  shellyIdentityRecord,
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
  async function run(
    op: ProfileOperation,
    pins: { locator: string; mac: string; generation: string }[] = []
  ) {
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
        // Warm the existing observation path before one authenticated Apply.
        // This is read-only orchestration, not a second admission authority.
        async function waitForOff(locators: string[], timeout: number) {
          if (!locators.length) return true
          const deadline = performance.now() + timeout
          while (performance.now() < deadline) {
            const status = await owner.request("status")
            setReply(status)
            const meters = await readShellyMeters(
              AbortSignal.timeout(4000),
              locators.join(",")
            ).catch(() => [])
            if (
              status.runtime_quiesced &&
              locators.every((locator) =>
                meters.some(
                  (section) =>
                    section.shellyLocator === locator &&
                    section.rows.some(
                      (row) => row.label === "Relay" && row.value === "OFF"
                    )
                )
              )
            )
              return true
            await new Promise((resolve) => setTimeout(resolve, 750))
          }
          return false
        }
        for (const pin of pins) {
          const record = shellyIdentityRecord(
            pin.locator,
            pin.mac,
            pin.generation
          )
          setMessage("Verifying new Shelly identity…")
          const observed = await owner.request("observeShelly", record)
          if (!observed.operation_accepted) {
            setMessage("Shelly identity or binding rejected.")
            return
          }
          if (!(await waitForOff([pin.locator], 30000))) {
            setMessage("New Shelly identity or OFF readback not confirmed.")
            return
          }
          const enrolled = await owner.request("enrollShelly", record)
          if (!enrolled.operation_accepted) {
            setMessage("Shelly identity not registered.")
            return
          }
        }
        if (op === "apply") {
          const selected = profile.devices
            .filter(
              (device) =>
                device.enabled &&
                device.driver === "shelly.switch_meter" &&
                profile.actuators.some((a) => a.device_id === device.id)
            )
            .map((device) => device.locator)
          if (selected.length) {
            setMessage("Preparing outputs for Apply…")
            // Give already-enrolled channels time to obtain real readback.
            // A presentation timeout must not veto an authoritative Apply.
            // The firmware still decides once; never retry an ambiguous write.
            await waitForOff(selected, 15000)
          }
        }
        const result = await owner.request("apply", "", preview.preview)
        setReply(result)
        if (result.result !== 13 || !result.active.neutral_ram) {
          setMessage(
            "Apply rejected or rolled back (" +
              (result.failure || result.result) +
              ")"
          )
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
              <form
                onSubmit={(event) => {
                  event.preventDefault()
                  const fields = new FormData(event.currentTarget)
                  const pins = profile.devices
                    .filter(
                      (d) => d.enabled && d.driver === "shelly.switch_meter"
                    )
                    .map((d) => ({
                      locator: d.locator,
                      mac: String(fields.get(d.id + "-mac") ?? "").trim(),
                      generation: String(fields.get(d.id + "-gen") ?? "4"),
                    }))
                    .filter((d) => d.mac)
                  try {
                    pins.forEach((p) =>
                      shellyIdentityRecord(p.locator, p.mac, p.generation)
                    )
                    void run("apply", pins)
                  } catch {
                    setMessage("Invalid new Shelly identity.")
                  }
                }}
              >
                <AppStack>
                  {profile.devices.some(
                    (d) => d.enabled && d.driver === "shelly.switch_meter"
                  ) && (
                    <details>
                      <summary>New Shelly identity (first Apply only)</summary>
                      {profile.devices
                        .filter(
                          (d) => d.enabled && d.driver === "shelly.switch_meter"
                        )
                        .map((d) => (
                          <AppStack key={d.id} gap="sm">
                            <p>
                              {d.label} · {d.locator}
                            </p>
                            <Input
                              name={d.id + "-mac"}
                              aria-label={d.label + " MAC address"}
                              placeholder="MAC address (new device only)"
                              disabled={busy}
                            />
                            <Input
                              name={d.id + "-gen"}
                              aria-label={d.label + " generation"}
                              defaultValue="4"
                              type="number"
                              min={3}
                              max={4}
                              disabled={busy}
                            />
                          </AppStack>
                        ))}
                    </details>
                  )}
                  <Button type="submit" disabled={busy || !valid}>
                    Apply
                  </Button>
                </AppStack>
              </form>
              <AppActionRow>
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
