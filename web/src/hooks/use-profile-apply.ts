import type { OwnerEndpoint, OwnerAction } from "@/domain/native-owner-profile"
import { useEffect, useRef, useState } from "react"
import { readSavedConfiguration } from "@/domain/native-saved-configuration"
import type { SavedConfiguration } from "@/domain/native-saved-configuration"
import { validateIpoProfile } from "@/domain/ipo-profile"

import type { IpoProfileV2 } from "@/domain/ipo-profile"
import { readShellyMeters } from "@/domain/native-shelly-meters"
import {
  requestConfiguration,
  requestOutput,
} from "@/domain/native-owner-profile"
import type {
  ProfileOperation,
  ProfileReply,
} from "@/domain/native-owner-profile"

export function useProfileApply({
  showOutputs,
  configurationGeneration,
  configurationSaved,
  reloadConfiguration,
}: {
  showOutputs: boolean
  configurationGeneration: number | null
  configurationSaved: (saved: SavedConfiguration) => void
  reloadConfiguration: () => void
}) {
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("")
  const [reply, setReply] = useState<ProfileReply | null>(null)
  const active = useRef(false)
  useEffect(() => {
    if (configurationGeneration === null) return
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout>
    function refresh() {
      if (active.current) {
        if (showOutputs) timer = setTimeout(refresh, 2000)
        return
      }
      void requestConfiguration("status", "", undefined, controller.signal)
        .then((status) => {
          if (!controller.signal.aborted && !active.current) setReply(status)
        })
        .catch(() => {
          if (!controller.signal.aborted && !active.current)
            setMessage("Controller configuration unavailable.")
        })
        .finally(() => {
          if (showOutputs && !controller.signal.aborted)
            timer = setTimeout(refresh, 2000)
        })
    }
    refresh()
    return () => {
      controller.abort()
      clearTimeout(timer)
    }
  }, [showOutputs, configurationGeneration])
  async function run(
    op: ProfileOperation,
    candidate?: IpoProfileV2
  ): Promise<boolean> {
    if (active.current || configurationGeneration === null) return false
    if (
      op === "applyAndSave" &&
      (!candidate ||
        validateIpoProfile(candidate, { allowEmptyDevices: true }).length)
    ) {
      setMessage("Invalid configuration.")
      return false
    }
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      if (op === "applyAndSave" && candidate) {
        const preview = await requestConfiguration(
          "preview",
          JSON.stringify(candidate),
          {
            base_generation: configurationGeneration,
            candidate_crc32: 0,
          }
        )
        setReply(preview)
        if (!preview.preview.valid || preview.result !== 1) {
          if (preview.result === 4) reloadConfiguration()
          setMessage(
            preview.result === 4
              ? "Configuration changed. Reloading current configuration."
              : "Validation rejected (" + preview.preview.status + ")"
          )
          return false
        }
        if (!preview.runtime_quiesced) {
          setMessage("Preparing outputs for Save…")
          const pause = await requestConfiguration("quiesce")
          setReply(pause)
          if (!pause.operation_accepted) {
            setMessage("Controller could not prepare outputs for Save.")
            return false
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
            return false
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
        const selected = candidate.devices
          .filter(
            (device) =>
              device.enabled &&
              device.driver === "shelly.switch_meter" &&
              candidate.actuators.some((a) => a.device_id === device.id)
          )
          .map((device) => device.locator)
        for (const locator of selected) {
          setMessage("Identifying Shelly…")
          const deadline = performance.now() + 30000
          let observed = await requestConfiguration("observeShelly", locator)
          while (!observed.operation_accepted && performance.now() < deadline) {
            await new Promise((resolve) => setTimeout(resolve, 750))
            observed = await requestConfiguration("observeShelly", locator)
          }
          if (
            !observed.operation_accepted ||
            !(await waitForOff([locator], 30000))
          ) {
            setMessage("Shelly identity or OFF readback unavailable.")
            return false
          }
          let enrolled = await requestConfiguration("enrollShelly", locator)
          const enrollDeadline = performance.now() + 10000
          while (
            !enrolled.operation_accepted &&
            performance.now() < enrollDeadline
          ) {
            await new Promise((resolve) => setTimeout(resolve, 750))
            enrolled = await requestConfiguration("enrollShelly", locator)
          }
          if (!enrolled.operation_accepted) {
            setMessage("Shelly identity rejected.")
            return false
          }
        }
        const result = await requestConfiguration(op, "", preview.preview)
        setReply(result)
        if (result.result === 14 && result.active.neutral_ram) {
          const saved = await readSavedConfiguration()
          if (saved.generation !== result.active.stored_generation) {
            reloadConfiguration()
            setMessage(
              "Configuration changed during readback. Reloading current configuration."
            )
            return false
          }
          configurationSaved(saved)
          setMessage(
            result.automation_requested || !preview.automation_requested
              ? "Configuration saved"
              : "Saved. Automation remains paused."
          )
          return true
        } else if (result.operation_accepted && result.active.neutral_ram) {
          reloadConfiguration()
          setMessage(
            "Permanent save failed. Check Safety and controller status."
          )
        } else {
          setMessage(
            "Configuration rejected or rolled back (" +
              (result.failure || result.result) +
              ")"
          )
        }
        return false
      }
      const result = await requestConfiguration(op)
      setReply(result)
      if (op === "quiesce" || op === "resume")
        setMessage(
          result.operation_accepted
            ? "Request accepted"
            : "Request not admitted"
        )
      return result.operation_accepted
    } catch {
      setMessage("Result unknown. Check status before retrying.")
      try {
        setReply(await requestConfiguration("status"))
      } catch {
        setReply(null)
      }
      if (op === "applyAndSave") reloadConfiguration()
      return false
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  async function command(endpoint: OwnerEndpoint, action: OwnerAction) {
    if (
      active.current ||
      !reply?.owner ||
      !endpoint.admitted ||
      reply.active.stored_generation !== configurationGeneration ||
      !reply.active.neutral_ram
    )
      return
    const context = reply.owner
    active.current = true
    setBusy(true)
    setMessage("")
    try {
      const fresh = await requestConfiguration("status")
      const next = fresh.owner?.endpoints.find(
        (e) => e.endpoint === endpoint.endpoint
      )
      if (
        !fresh.owner ||
        !next ||
        !next.admitted ||
        fresh.active.stored_generation !== configurationGeneration ||
        !fresh.active.neutral_ram ||
        fresh.owner.boot_id !== context.boot_id ||
        fresh.owner.configuration_generation !==
          context.configuration_generation ||
        next.locator !== endpoint.locator ||
        next.role !== endpoint.role ||
        next.min_on_ms !== endpoint.min_on_ms ||
        next.min_off_ms !== endpoint.min_off_ms ||
        next.lifecycle_generation !== endpoint.lifecycle_generation ||
        next.revision !== endpoint.revision
      ) {
        setReply(fresh)
        setMessage("Output changed. Check its current state.")
        return
      }
      await requestOutput(fresh.owner, next, action)
      setMessage("Command accepted. Check output status for physical state.")
      setReply(await requestConfiguration("status"))
    } catch {
      setMessage("Command rejected or result unknown.")
      try {
        setReply(await requestConfiguration("status"))
      } catch {
        setReply(null)
      }
    } finally {
      active.current = false
      setBusy(false)
    }
  }
  return { busy, message, reply, run, command }
}
