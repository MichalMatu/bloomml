import { useMemo, useRef, useState } from "react"
import { useIpoDraft } from "@/hooks/use-ipo-draft"
import {
  removeDraftDevice,
  disableOrphanLightSchedule,
  updateDraftSignalSource,
  removeDraftActuator,
  removeDraftProcessLinks,
  removeDraftLink,
} from "@/domain/ipo-draft-graph"
import {
  saveDraftOutput,
  saveNativeDraftOutput,
} from "@/domain/ipo-output-settings"
import type { OutputSettings } from "@/domain/ipo-output-settings"
import { addDraftProcessLink } from "@/domain/ipo-process-view"
import { editProcessInput } from "@/domain/ipo-process-inputs"
import { patchDraftTarget } from "@/domain/ipo-control-draft"
import { applyInputSettings } from "@/domain/ipo-input-settings"
import type { InputSettings } from "@/domain/ipo-input-settings"
import { addBoardInput, assignBoardInput } from "@/domain/native-ble-sensors"
import type { BoardInput } from "@/domain/native-ble-sensors"
import {
  assignSensor,
  bleDriver,
  sensorLocator,
  sensorName,
} from "@/domain/native-ble-sensors"
import type { BleSensor, SensorRole } from "@/domain/native-ble-sensors"
import {
  DRIVER_CATALOG,
  EFFECT_ROLE,
  PROCESS_CATALOG,
} from "@/domain/ipo-catalog"
import type {
  DriverId,
  OutputRole,
  ProcessKind,
  SignalRole,
} from "@/domain/ipo-catalog"
import {
  assessIpoProfile,
  createIpoDevice,
  outputChannels,
  readIpoDraftFile,
  validateIpoProfile,
} from "@/domain/ipo-profile"
import type {
  Actuator,
  Device,
  IpoProfileV2,
  Process,
  Targets,
} from "@/domain/ipo-profile"
import { assessCrowPanelProfile } from "@/domain/ipo-board-readiness"

const idFromCount = (prefix: string, ids: readonly string[]): string => {
  let n = 1
  while (ids.includes(prefix + n)) n += 1
  return prefix + n
}

export function useIpoEditor(showResearchLinks: boolean) {
  const {
    profile,
    setProfile,
    reset: resetDraft,
    storageLabel,
  } = useIpoDraft(!showResearchLinks)
  const [newDriver, setNewDriver] = useState<DriverId>("rf433.binary_socket")
  const [newOutputRole, setNewOutputRole] = useState<OutputRole>("exhaust_fan")
  const [newProcessKind, setNewProcessKind] =
    useState<ProcessKind>("circulation")
  const [newLinkProcess, setNewLinkProcess] = useState("temperature")
  const [newLinkOutput, setNewLinkOutput] = useState("exhaust")
  const [message, setMessage] = useState<string | null>(null)
  const [importErrors, setImportErrors] = useState<string[]>([])
  const inputFile = useRef<HTMLInputElement>(null)
  const errors = useMemo(
    () =>
      validateIpoProfile(profile, { allowEmptyDevices: !showResearchLinks }),
    [profile, showResearchLinks]
  )
  const warnings = useMemo(() => assessIpoProfile(profile), [profile])
  const valid = errors.length === 0
  const firmwareReadiness = useMemo(
    () =>
      assessCrowPanelProfile(profile, {
        allowEmptyDevices: !showResearchLinks,
      }),
    [profile, showResearchLinks]
  )

  const inputDevices = profile.devices.filter((d) =>
    DRIVER_CATALOG[d.driver].channels.some((c) => c.direction === "input")
  )
  const outputDevices = profile.devices.filter((d) =>
    DRIVER_CATALOG[d.driver].channels.some((c) => c.direction === "output")
  )
  const canAddDevice = profile.devices.length < 24
  const canAddActuator = profile.actuators.length < 24
  const canAddProcess = profile.processes.length < 16
  const canAddLink = profile.links.length < 48

  function changeDevice(id: string, patch: Partial<Device>) {
    setProfile((previous) => ({
      ...previous,
      devices: previous.devices.map((d) =>
        d.id === id ? { ...d, ...patch } : d
      ),
    }))
    setMessage(null)
  }
  function changeActuator(id: string, patch: Partial<Actuator>) {
    setProfile((previous) => ({
      ...previous,
      actuators: previous.actuators.map((a) =>
        a.id === id ? { ...a, ...patch } : a
      ),
    }))
    setMessage(null)
  }
  function changeProcess(id: string, patch: Partial<Process>) {
    setProfile((previous) => ({
      ...previous,
      processes: previous.processes.map((p) =>
        p.id === id ? { ...p, ...patch } : p
      ),
    }))
    setMessage(null)
  }
  function addDevice(driver: DriverId = newDriver) {
    if (!canAddDevice) return
    const id = idFromCount(
      "device_",
      profile.devices.map((d) => d.id)
    )
    const created = createIpoDevice(id, driver)
    setProfile((previous) => ({
      ...previous,
      devices: [...previous.devices, created],
    }))
    setMessage(
      "Device added to the draft. Check its address and driver support."
    )
  }
  function deviceIsUsed(id: string) {
    return (
      profile.signals.some((signal) =>
        signal.sources.some((source) => source.device_id === id)
      ) || profile.actuators.some((actuator) => actuator.device_id === id)
    )
  }
  function removeDevice(id: string) {
    setProfile((previous) => {
      const next = removeDraftDevice(previous, id)
      return showResearchLinks ? next : disableOrphanLightSchedule(next)
    })
    setMessage("Device and related links removed from the draft.")
  }
  function updateSource(role: SignalRole, priority: number, selected: string) {
    setProfile((previous) =>
      updateDraftSignalSource(previous, role, priority, selected)
    )
    setMessage(null)
  }
  function addActuator() {
    if (!canAddActuator || outputDevices.length === 0) return
    const used = new Set(
      profile.actuators.map((a) => a.device_id + "|" + a.channel)
    )
    const device = outputDevices.find((d) =>
      outputChannels(d.driver).some(
        (channel) => !used.has(d.id + "|" + channel)
      )
    )
    if (!device) {
      setMessage("No free output channel. Add an output device.")
      return
    }
    const channel = outputChannels(device.driver).find(
      (c) => !used.has(device.id + "|" + c)
    )
    if (!channel) return
    const item: Actuator = {
      id: idFromCount(
        "output_",
        profile.actuators.map((a) => a.id)
      ),
      device_id: device.id,
      channel,
      role: newOutputRole,
      safe_state: "off",
      min_on_ms: 0,
      min_off_ms: 0,
    }
    setProfile((previous) => ({
      ...previous,
      actuators: [...previous.actuators, item],
    }))
    setMessage("Output added to the draft. Select its role and minimum times.")
  }
  function saveOutputSettings(
    id: string | null,
    settings: OutputSettings
  ): string | null {
    const result = (
      showResearchLinks ? saveDraftOutput : saveNativeDraftOutput
    )(profile, id, settings)
    if (!result.ok) {
      switch (result.reason) {
        case "linked_role":
          return showResearchLinks
            ? "Unlink incompatible processes before changing the role."
            : "This imported mapping has incompatible legacy links. Remove and add the output to change its role; the controller remains unchanged."
        case "duplicate_device":
          return "This physical address is already configured."
        case "capacity":
          return "The draft is full."
        case "invalid_times":
          return "Enter valid ON and OFF times."
        case "ambiguous_mapping":
          return "Multiple mappings need review."
        default:
          return "Check the device name and address."
      }
    }
    setProfile(result.profile)
    setMessage(null)
    return null
  }
  function removeActuator(id: string) {
    setProfile((previous) => {
      const next = removeDraftActuator(previous, id)
      return showResearchLinks ? next : disableOrphanLightSchedule(next)
    })
    setMessage("Output and its links removed.")
  }
  function addProcess(kind: ProcessKind = newProcessKind): boolean {
    if (!canAddProcess) return false
    if (
      kind === "co2_safety" &&
      profile.processes.some((p) => p.kind === "co2_safety")
    )
      return false
    const created: Process = {
      id: idFromCount(
        "process_",
        profile.processes.map((p) => p.id)
      ),
      kind,
      enabled: true,
    }
    setProfile((previous) => ({
      ...previous,
      processes: [...previous.processes, created],
    }))
    setMessage("Process added to the draft. Firmware support may be required.")
    return true
  }
  function removeProcess(id: string) {
    const process = profile.processes.find((p) => p.id === id)
    if (!process || PROCESS_CATALOG[process.kind].protected) return
    setProfile((previous) => removeDraftProcessLinks(previous, id))
    setMessage("Process and its links removed.")
  }
  const linkProcess = profile.processes.find((p) => p.id === newLinkProcess)
  const linkActuator = profile.actuators.find((a) => a.id === newLinkOutput)
  const candidateEffect =
    linkProcess && linkActuator
      ? PROCESS_CATALOG[linkProcess.kind].effects.find(
          (effect) => EFFECT_ROLE[effect] === linkActuator.role
        )
      : undefined
  function changeProcessInput(
    process: Process,
    role: SignalRole,
    priority: number,
    selected: string
  ): boolean {
    const next = editProcessInput(profile, process, role, priority, selected)
    if (!next) return false
    setProfile(next)
    setMessage(null)
    return true
  }
  function linkProcessOutput(processId: string, outputId: string): boolean {
    const next = addDraftProcessLink(profile, processId, outputId)
    if (!next) {
      setMessage("Link unavailable or already assigned.")
      return false
    }
    setProfile(next)
    setMessage(null)
    return true
  }
  function addLink() {
    if (!candidateEffect || !canAddLink || !linkProcess || !linkActuator) return
    linkProcessOutput(linkProcess.id, linkActuator.id)
  }
  function removeLink(index: number) {
    setProfile((previous) => removeDraftLink(previous, index))
  }
  function changeProfileId(id: string) {
    setProfile((p) => ({ ...p, profile_id: id }))
    setMessage(null)
  }
  function resetProfile() {
    resetDraft()
    setImportErrors([])
    setMessage("Mint draft restored.")
  }
  function updateControl(patch: Partial<IpoProfileV2["control"]>) {
    setProfile((previous) => ({
      ...previous,
      control: { ...previous.control, ...patch },
    }))
    setMessage(null)
  }
  function updateTarget(
    period: "day" | "night",
    field: keyof Targets,
    value: number | boolean
  ) {
    setProfile((previous) => ({
      ...previous,
      control: patchDraftTarget(previous.control, period, field, value),
    }))
    setMessage(null)
  }
  async function importFile(file: File) {
    const imported = await readIpoDraftFile(file, {
      allowEmptyDevices: !showResearchLinks,
    })
    if (!imported.success) {
      setImportErrors(imported.errors)
      setMessage(
        "Import rejected. Only v2 and explicit v1 migration are supported."
      )
      return
    }
    setProfile(imported.profile)
    setImportErrors([])
    setMessage(
      imported.migrated
        ? "V1 imported and migrated to a v2 draft. Review the links."
        : "V2 draft imported. Nothing was sent to the controller."
    )
  }
  function downloadDraft() {
    if (!valid) {
      setMessage("Fix the configuration errors first.")
      return
    }
    // Compact JSON is the form bounded by the ESP32 firmware parser, unlike
    // pretty-printed drafts whose whitespace can exceed the device limit.
    const blob = new Blob([JSON.stringify(profile)], {
      type: "application/json",
    })
    const url = URL.createObjectURL(blob)
    const a = document.createElement("a")
    a.href = url
    a.download = profile.profile_id + ".ipo-v2.draft.json"
    a.click()
    URL.revokeObjectURL(url)
    setMessage("Draft exported. The controller is unchanged.")
  }

  function addOnboardSensor(input: BoardInput) {
    setProfile((previous) => addBoardInput(previous, input))
    setMessage(null)
  }
  function changeBoardAssignment(id: string, enabled: boolean) {
    setProfile((previous) => assignBoardInput(previous, id, enabled))
    setMessage(null)
  }
  function addBleSensor(sensor: BleSensor) {
    const locator = sensorLocator(sensor)
    setProfile((previous) => {
      if (
        previous.devices.length >= 24 ||
        previous.devices.some(
          (d) => d.locator.toLowerCase() === locator.toLowerCase()
        )
      )
        return previous
      const id = idFromCount(
        "device_",
        previous.devices.map((d) => d.id)
      )
      return {
        ...previous,
        devices: [
          ...previous.devices,
          {
            ...createIpoDevice(id, bleDriver(sensor)),
            locator,
            label: sensorName(sensor),
          },
        ],
      }
    })
    setMessage(null)
  }

  function saveSensorSettings(
    id: string,
    settings: InputSettings
  ): string | null {
    const result = applyInputSettings(profile, id, settings)
    if (!result.ok) {
      return result.reason === "capacity"
        ? "All source slots are occupied."
        : result.reason === "invalid_name"
          ? "Enter a valid name."
          : "Invalid sensor settings."
    }
    setProfile(result.profile)
    setMessage(null)
    return null
  }

  function changeSensorAssignment(
    id: string,
    role: Exclude<SensorRole, "custom">,
    priority: number
  ) {
    const next = assignSensor(profile, id, role, priority)
    if (!next) {
      setMessage("Assignment unavailable: all source slots are occupied.")
      return
    }
    setProfile(next)
    setMessage(null)
  }

  return {
    profile,
    storageLabel,
    newDriver,
    setNewDriver,
    newOutputRole,
    setNewOutputRole,
    newProcessKind,
    setNewProcessKind,
    newLinkProcess,
    setNewLinkProcess,
    newLinkOutput,
    setNewLinkOutput,
    message,
    importErrors,
    inputFile,
    errors,
    warnings,
    valid,
    firmwareReadiness,
    inputDevices,
    outputDevices,
    canAddDevice,
    canAddActuator,
    canAddProcess,
    canAddLink,
    changeDevice,
    changeActuator,
    changeProcess,
    addDevice,
    deviceIsUsed,
    removeDevice,
    updateSource,
    addActuator,
    saveOutputSettings,
    removeActuator,
    addProcess,
    removeProcess,
    candidateEffect,
    linkProcessOutput,
    changeProcessInput,
    addLink,
    removeLink,
    changeProfileId,
    resetProfile,
    updateControl,
    updateTarget,
    importFile,
    downloadDraft,
    addOnboardSensor,
    changeBoardAssignment,
    addBleSensor,
    saveSensorSettings,
    changeSensorAssignment,
  }
}
