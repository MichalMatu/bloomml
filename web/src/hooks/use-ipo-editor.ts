import { useMemo, useRef, useState } from "react"
import { useIpoDraft } from "@/hooks/use-ipo-draft"
import { useProfileApply } from "@/hooks/use-profile-apply"
import {
  removeDraftDevice,
  disableOrphanLightSchedule,
  updateDraftSignalSource,
  removeDraftActuator,
  removeDraftProcessLinks,
  removeDraftLink,
  nextProfileId,
} from "@/domain/ipo-draft-graph"
import {
  saveDraftOutput,
  saveNativeDraftOutput,
  draftOutputDevices,
} from "@/domain/ipo-output-settings"
import type { OutputSettings } from "@/domain/ipo-output-settings"
import { addDraftProcessLink } from "@/domain/ipo-process-view"
import { patchDraftTarget } from "@/domain/ipo-control-draft"
import {
  applyInputSettings,
  draftInputDevices,
} from "@/domain/ipo-input-settings"
import type { InputSettings } from "@/domain/ipo-input-settings"
import { addBoardInput, assignBoardInput } from "@/domain/native-ble-sensors"
import type { BoardInput } from "@/domain/native-ble-sensors"
import { assignSensor } from "@/domain/native-ble-sensors"
import type { RuntimeBleInput, SensorRole } from "@/domain/native-ble-sensors"
import { EFFECT_ROLE, PROCESS_CATALOG } from "@/domain/ipo-catalog"
import type {
  DriverId,
  OutputRole,
  ProcessKind,
  SignalRole,
} from "@/domain/ipo-catalog"
import {
  MAX_IPO_DEVICES,
  MAX_IPO_ACTUATORS,
  MAX_IPO_PROCESSES,
  MAX_IPO_LINKS,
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

export function useIpoEditor(showResearchLinks: boolean, showOutputs = false) {
  const {
    profile,
    setProfile: setLocalProfile,
    reset: resetDraft,
    configurationGeneration,
    configurationProblem,
    configurationSaved,
    reloadConfiguration,
  } = useIpoDraft(!showResearchLinks)
  const operation = useProfileApply({
    showOutputs,
    configurationGeneration,
    configurationSaved,
    reloadConfiguration,
  })
  function setProfile(
    update: IpoProfileV2 | ((previous: IpoProfileV2) => IpoProfileV2)
  ): Promise<boolean> {
    if (showResearchLinks) {
      setLocalProfile(update)
      return Promise.resolve(true)
    }
    if (operation.busy || configurationGeneration === null)
      return Promise.resolve(false)
    const candidate = typeof update === "function" ? update(profile) : update
    if (JSON.stringify(candidate) === JSON.stringify(profile))
      return Promise.resolve(true)
    return operation.run("applyAndSave", candidate)
  }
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

  const inputDevices = draftInputDevices(profile)
  const outputDevices = draftOutputDevices(profile)
  const canAddDevice = profile.devices.length < MAX_IPO_DEVICES
  const canAddActuator = profile.actuators.length < MAX_IPO_ACTUATORS
  const canAddProcess = profile.processes.length < MAX_IPO_PROCESSES
  const canAddLink = profile.links.length < MAX_IPO_LINKS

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
    setMessage(null)
    return setProfile((previous) => ({
      ...previous,
      processes: previous.processes.map((p) =>
        p.id === id ? { ...p, ...patch } : p
      ),
    }))
  }
  function addDevice(driver: DriverId = newDriver) {
    if (!canAddDevice) return
    const id = nextProfileId(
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
    setMessage(null)
    return setProfile((previous) => {
      const next = removeDraftDevice(previous, id)
      return showResearchLinks ? next : disableOrphanLightSchedule(next)
    })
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
      id: nextProfileId(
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
  async function saveOutputSettings(
    id: string | null,
    settings: OutputSettings
  ): Promise<string | null> {
    const result = (
      showResearchLinks ? saveDraftOutput : saveNativeDraftOutput
    )(profile, id, settings)
    if (!result.ok) {
      switch (result.reason) {
        case "linked_role":
          return showResearchLinks
            ? "Unlink incompatible processes before changing the role."
            : "The output role is incompatible with its configuration."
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
    setMessage(null)
    return (await setProfile(result.profile))
      ? null
      : "Save not confirmed. Check controller status."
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
      id: nextProfileId(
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
    if (showResearchLinks) {
      resetDraft()
      setImportErrors([])
      setMessage("Draft reset.")
    }
    // Native reset is not a casual draft action; use individual removals.
  }
  function updateControl(patch: Partial<IpoProfileV2["control"]>) {
    setMessage(null)
    return setProfile((previous) => ({
      ...previous,
      control: { ...previous.control, ...patch },
    }))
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
      setMessage("Import rejected. Choose a current configuration file.")
      return
    }
    setImportErrors([])
    if (!(await setProfile(imported.profile))) {
      setImportErrors(["Import not confirmed by controller."])
      return
    }
    setMessage(showResearchLinks ? "Configuration imported." : null)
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
    setMessage(null)
    return setProfile((previous) => {
      const next = addBoardInput(previous, input)
      const device = next.devices.find((d) => d.locator === input.locator)
      return device ? assignBoardInput(next, device.id, true) : next
    })
  }
  function changeBoardAssignment(id: string, enabled: boolean) {
    setMessage(null)
    return setProfile((previous) => assignBoardInput(previous, id, enabled))
  }
  function addBleSensor(
    sensor: RuntimeBleInput,
    role: "inside" | "outside" | "none" = "inside"
  ) {
    if (
      profile.devices.length >= MAX_IPO_DEVICES ||
      profile.devices.some((d) => d.driver === sensor.driver)
    ) {
      return Promise.resolve(false)
    }
    const id = nextProfileId(
      "device_",
      profile.devices.map((d) => d.id)
    )
    const next = {
      ...profile,
      devices: [
        ...profile.devices,
        {
          ...createIpoDevice(id, sensor.driver),
          locator: sensor.locator,
          label: sensor.label,
        },
      ],
    }
    const candidate = assignSensor(next, id, role, 3)
    if (!candidate) return Promise.resolve(false)
    return setProfile(candidate)
  }

  async function saveSensorSettings(
    id: string,
    settings: InputSettings
  ): Promise<string | null> {
    const result = applyInputSettings(profile, id, settings)
    if (!result.ok) {
      return result.reason === "capacity"
        ? "All source slots are occupied."
        : result.reason === "invalid_name"
          ? "Enter a valid name."
          : "Invalid sensor settings."
    }
    setMessage(null)
    return (await setProfile(result.profile))
      ? null
      : "Save not confirmed. Check controller status."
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
    setMessage(null)
    return setProfile(next)
  }

  return {
    profile,
    configurationGeneration,
    operation,
    configurationProblem,
    configurationSaved,
    reloadConfiguration,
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
