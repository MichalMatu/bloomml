import type { OwnerEndpoint, OwnerAction } from "@/domain/native-owner-profile"
import { useEffect, useRef, useState } from "react"
import type { MouseEvent } from "react"
import { AppActionRow, AppStack } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import { readShellyMeters } from "@/domain/native-shelly-meters"
import {
  requestConfiguration,
  requestOutput,
  shellyIdentityRecord,
} from "@/domain/native-owner-profile"
import type {
  ProfileOperation,
  ProfileReply,
} from "@/domain/native-owner-profile"

export function ProfileApply({
  profile,
  valid,
  showOutputs,
  configurationGeneration,
  configurationSaved,
  reloadConfiguration,
}: {
  profile: IpoProfileV2
  valid: boolean
  showOutputs: boolean
  configurationGeneration: number
  configurationSaved: (generation: number) => void
  reloadConfiguration: () => void
}) {
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("")
  const [reply, setReply] = useState<ProfileReply | null>(null)
  const active = useRef(false)
  const draft = JSON.stringify(profile)
  useEffect(() => {
    const controller = new AbortController()
    void requestConfiguration("status", "", undefined, controller.signal)
      .then((status) => {
        if (!controller.signal.aborted && !active.current) setReply(status)
      })
      .catch(() => {
        if (!controller.signal.aborted && !active.current)
          setMessage("Controller configuration unavailable.")
      })
    return () => controller.abort()
  }, [])
  async function run(
    op: ProfileOperation,
    pins: { locator: string; mac: string; generation: string }[] = []
  ) {
    if (active.current) return
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      if (op === "applyAndSave") {
        const preview = await requestConfiguration("preview", draft, {
          base_generation: configurationGeneration,
          candidate_crc32: 0,
        })
        setReply(preview)
        if (!preview.preview.valid || preview.result !== 1) {
          setMessage(
            preview.result === 4
              ? "Saved configuration changed. Reload it before saving."
              : "Validation rejected (" + preview.preview.status + ")"
          )
          return
        }
        if (!preview.runtime_quiesced) {
          setMessage("Preparing outputs for Save…")
          const pause = await requestConfiguration("quiesce")
          setReply(pause)
          if (!pause.operation_accepted) {
            setMessage("Controller could not prepare outputs for Save.")
            return
          }
          // Await the existing serialized transition; read status only.
          // A timeout never authorizes reconfiguration or retries a write.
          let status = pause
          const deadline = performance.now() + 15000
          while (!status.runtime_quiesced && performance.now() < deadline) {
            await new Promise((resolve) => setTimeout(resolve, 350))
            status = await requestConfiguration("status")
            setReply(status)
          }
          if (!status.runtime_quiesced) {
            setMessage("Outputs not confirmed safe for Save.")
            return
          }
        }
        // Warm the existing observation path before one save request.
        // This is read-only orchestration, not a second admission authority.
        async function waitForOff(locators: string[], timeout: number) {
          if (!locators.length) return true
          const deadline = performance.now() + timeout
          while (performance.now() < deadline) {
            const status = await requestConfiguration("status")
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
          const observed = await requestConfiguration("observeShelly", record)
          if (!observed.operation_accepted) {
            setMessage("Shelly identity or binding rejected.")
            return
          }
          if (!(await waitForOff([pin.locator], 30000))) {
            setMessage("New Shelly identity or OFF readback not confirmed.")
            return
          }
          const enrolled = await requestConfiguration("enrollShelly", record)
          if (!enrolled.operation_accepted) {
            setMessage("Shelly identity not registered.")
            return
          }
        }
        const selected = profile.devices
          .filter(
            (device) =>
              device.enabled &&
              device.driver === "shelly.switch_meter" &&
              profile.actuators.some((a) => a.device_id === device.id)
          )
          .map((device) => device.locator)
        if (selected.length) {
          setMessage("Preparing outputs for Save…")
          // Give already-enrolled channels time to obtain real readback.
          // The firmware still decides once; never retry an ambiguous write.
          await waitForOff(selected, 15000)
        }
        const result = await requestConfiguration(op, "", preview.preview)
        setReply(result)
        if (result.result === 14 && result.active.neutral_ram) {
          configurationSaved(result.active.stored_generation)
          setMessage("Configuration saved")
        } else if (result.operation_accepted && result.active.neutral_ram) {
          setMessage("Configuration in memory · permanent save failed")
        } else {
          setMessage(
            "Configuration rejected or rolled back (" +
              (result.failure || result.result) +
              ")"
          )
        }
        return
      }
      const result = await requestConfiguration(op)
      setReply(result)
      if (op === "quiesce" || op === "resume")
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
  async function confirmRfOff(event: MouseEvent<HTMLButtonElement>) {
    const slot = event.currentTarget.dataset.slot
    if (!slot || active.current) return
    active.current = true
    setBusy(true)
    try {
      const result = await requestConfiguration("confirmRfOff", slot)
      setReply(result)
      setMessage(
        result.operation_accepted
          ? "Operator observation recorded: RF433 socket " + slot + " is OFF."
          : "OFF observation was not recorded. Pause the controller and check the socket."
      )
    } catch {
      setMessage("OFF observation unavailable. Refresh before retrying.")
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  async function command(endpoint: OwnerEndpoint, action: OwnerAction) {
    if (active.current || !reply?.owner) return
    const context = reply.owner
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      await requestOutput(context, endpoint, action)
      setMessage("Command accepted. Check output status for physical state.")
      setReply(await requestConfiguration("status"))
    } catch {
      setMessage("Result unknown or rejected. Refresh status before retrying.")
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  return (
    <Card>
      <CardHeader>
        <CardTitle>Controller configuration</CardTitle>
      </CardHeader>
      <CardContent>
        <AppStack>
          <form
            onSubmit={(event) => {
              event.preventDefault()
              const fields = new FormData(event.currentTarget)
              const pins = profile.devices
                .filter((d) => d.enabled && d.driver === "shelly.switch_meter")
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
                void run("applyAndSave", pins)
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
                  <summary>New Shelly identity</summary>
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
              <Button type="submit" disabled={busy || !valid || !reply}>
                Save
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
            <Button
              variant="outline"
              disabled={busy}
              onClick={reloadConfiguration}
            >
              Reload saved configuration
            </Button>
          </AppActionRow>
          {showOutputs &&
            Array.from(
              new Set(
                profile.devices
                  .filter(
                    (device) =>
                      device.enabled &&
                      device.driver === "rf433.binary_socket" &&
                      /^socket:[1-3]$/.test(device.locator) &&
                      profile.actuators.some(
                        (output) => output.device_id === device.id
                      )
                  )
                  .map((device) => device.locator.slice(-1))
              )
            ).map((slot) => (
              <Button
                variant="outline"
                key={slot}
                disabled={busy}
                data-slot={slot}
                onClick={confirmRfOff}
              >
                Confirm I saw RF433 socket {slot} OFF
              </Button>
            ))}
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
          </AppActionRow>
          {showOutputs &&
            reply?.owner?.endpoints.map((endpoint) => (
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
                    ? "Manual intent " + (endpoint.requested_on ? "ON" : "OFF")
                    : "AUTO"}
                </p>
                {endpoint.operator_off_observed && (
                  <p>OFF observed by operator</p>
                )}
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
          {busy && <p role="status">Working…</p>}
          {message && <p role="status">{message}</p>}
        </AppStack>
      </CardContent>
    </Card>
  )
}
