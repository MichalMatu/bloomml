import type { OwnerEndpoint, OwnerAction } from "@/domain/native-owner-profile"
import { useEffect, useRef, useState } from "react"
import { readSavedConfiguration } from "@/domain/native-saved-configuration"
import type { SavedConfiguration } from "@/domain/native-saved-configuration"
import { validateIpoProfile } from "@/domain/ipo-profile"

import type { IpoProfileV2 } from "@/domain/ipo-profile"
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
        const before = await requestConfiguration("status")
        setReply(before)
        if (before.active.stored_generation !== configurationGeneration) {
          reloadConfiguration()
          setMessage("Configuration changed. Reloading current configuration.")
          return false
        }
        if (before.fault_locked) {
          setMessage("Output fault. Check Safety and Diagnostics.")
          return false
        }
        if (!before.runtime_quiesced) {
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
        const selected = candidate.devices
          .filter(
            (device) =>
              device.enabled &&
              device.driver === "shelly.switch_meter" &&
              candidate.actuators.some((a) => a.device_id === device.id)
          )
          .map((device) => device.locator)
        for (const locator of selected) {
          // One firmware operation identifies, observes and pins the device.
          setMessage("Identifying and qualifying Shelly…")
          let enrolled = await requestConfiguration("enrollShelly", locator)
          const enrollDeadline = performance.now() + 70000
          while (
            !enrolled.operation_accepted &&
            performance.now() < enrollDeadline
          ) {
            await new Promise((resolve) => setTimeout(resolve, 750))
            enrolled = await requestConfiguration("enrollShelly", locator)
          }
          if (!enrolled.operation_accepted) {
            setMessage("Shelly identity or OFF qualification unavailable.")
            return false
          }
        }
        const result = await requestConfiguration(op, JSON.stringify(candidate), configurationGeneration)
        setReply(result)
        if (result.operation_accepted && result.result === 14 && result.active.neutral_ram) {
          const saved = await readSavedConfiguration()
          if (saved.generation !== result.active.stored_generation) {
            reloadConfiguration()
            setMessage(
              "Configuration changed during readback. Reloading current configuration."
            )
            return false
          }
          configurationSaved(saved)
          // Save is complete before a separate normal automation request.
          let resumed = result.automation_requested
          if (!resumed && before.automation_requested) {
            const resume = await requestConfiguration("resume").catch(() => null)
            if (resume) {
              setReply(resume)
              resumed = resume.operation_accepted
            }
          }
          setMessage(
            resumed || !before.automation_requested
              ? "Configuration saved"
              : "Saved. Automation remains paused."
          )
          return true
        } else if (result.result === 4) {
          reloadConfiguration()
          setMessage("Configuration changed. Reloading current configuration.")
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
      await requestOutput(context, endpoint, action)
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
