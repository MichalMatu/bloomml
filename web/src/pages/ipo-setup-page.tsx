import { useMemo, useRef, useState } from "react"
import { IpoOutputsTab } from "@/components/ipo-editor/outputs-tab"
import { IpoProcessesTab } from "@/components/ipo-editor/processes-tab"
import { IpoTargetsTab } from "@/components/ipo-editor/targets-tab"
import { IpoValidationTab } from "@/components/ipo-editor/validation-tab"
import { IpoDevicesTab } from "@/components/ipo-editor/devices-tab"
import { IpoSignalsTab } from "@/components/ipo-editor/signals-tab"
import {
  AppActionRow,
  AppPage,
  AppPageFooter,
  AppPageHeader,
  AppTabsList,
} from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import { Tabs, TabsTrigger } from "@/components/ui/tabs"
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
  createDefaultIpoProfile,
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
  ProcessLink,
  Targets,
} from "@/domain/ipo-profile"
import { assessCrowPanelProfile } from "@/domain/ipo-board-readiness"
import { navigate, ROUTES } from "@/lib/routing"

const idFromCount = (prefix: string, ids: readonly string[]): string => {
  let n = 1
  while (ids.includes(prefix + n)) n += 1
  return prefix + n
}
function parseSource(
  value: string
): { device_id: string; channel: string } | null {
  if (value === "none") return null
  const [device_id, channel] = value.split("|")
  return device_id && channel ? { device_id, channel } : null
}

export function IpoSetupPage({
  showResearchLinks = true,
}: { showResearchLinks?: boolean } = {}) {
  const [profile, setProfile] = useState<IpoProfileV2>(createDefaultIpoProfile)
  const [newDriver, setNewDriver] = useState<DriverId>("rf433.binary_socket")
  const [newOutputRole, setNewOutputRole] = useState<OutputRole>("exhaust_fan")
  const [newProcessKind, setNewProcessKind] =
    useState<ProcessKind>("circulation")
  const [newLinkProcess, setNewLinkProcess] = useState("temperature")
  const [newLinkOutput, setNewLinkOutput] = useState("exhaust")
  const [message, setMessage] = useState<string | null>(null)
  const [importErrors, setImportErrors] = useState<string[]>([])
  const inputFile = useRef<HTMLInputElement>(null)
  const errors = useMemo(() => validateIpoProfile(profile), [profile])
  const warnings = useMemo(() => assessIpoProfile(profile), [profile])
  const valid = errors.length === 0
  const firmwareReadiness = useMemo(
    () => assessCrowPanelProfile(profile),
    [profile]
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
  function addDevice() {
    if (!canAddDevice) return
    const id = idFromCount(
      "device_",
      profile.devices.map((d) => d.id)
    )
    const created = createIpoDevice(id, newDriver)
    setProfile((previous) => ({
      ...previous,
      devices: [...previous.devices, created],
    }))
    setMessage(
      "Dodano urządzenie. Sprawdź adres; nowe urządzenia wymagają implementacji adaptera firmware."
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
      const detached = previous.actuators
        .filter((a) => a.device_id === id)
        .map((a) => a.id)
      return {
        ...previous,
        devices: previous.devices.filter((d) => d.id !== id),
        signals: previous.signals.map((s) => ({
          ...s,
          sources: s.sources.filter((source) => source.device_id !== id),
        })),
        actuators: previous.actuators.filter((a) => a.device_id !== id),
        links: previous.links.filter(
          (link) => !detached.includes(link.actuator_id)
        ),
      }
    })
    setMessage("Usunięto urządzenie i zależne powiązania wyłącznie ze szkicu.")
  }
  function updateSource(role: SignalRole, priority: number, selected: string) {
    setProfile((previous) => {
      const binding = previous.signals.find((s) => s.role === role) ?? {
        role,
        sources: [],
      }
      const updated = [...binding.sources]
      const item = parseSource(selected)
      if (item) updated[priority] = item
      else updated.splice(priority, 1)
      const sources = updated.filter((s) => s != null)
      const signals = previous.signals.filter((s) => s.role !== role)
      return { ...previous, signals: [...signals, { role, sources }] }
    })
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
      setMessage(
        "Nie ma wolnego kanału wyjściowego. Dodaj urządzenie wykonawcze."
      )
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
    setMessage(
      "Dodano logiczne wyjście. Wybierz rolę i czas minimum; nie zmienia to fizycznych wyjść."
    )
  }
  function removeActuator(id: string) {
    setProfile((previous) => ({
      ...previous,
      actuators: previous.actuators.filter((a) => a.id !== id),
      links: previous.links.filter((link) => link.actuator_id !== id),
    }))
    setMessage("Usunięto logiczne wyjście wraz z jego powiązaniami.")
  }
  function addProcess() {
    if (!canAddProcess) return
    if (
      newProcessKind === "co2_safety" &&
      profile.processes.some((p) => p.kind === "co2_safety")
    )
      return
    const created: Process = {
      id: idFromCount(
        "process_",
        profile.processes.map((p) => p.id)
      ),
      kind: newProcessKind,
      enabled: true,
    }
    setProfile((previous) => ({
      ...previous,
      processes: [...previous.processes, created],
    }))
    setMessage(
      "Dodano proces do szkicu IPO. Obsługa nowych procesów w firmware wymaga implementacji."
    )
  }
  function removeProcess(id: string) {
    const process = profile.processes.find((p) => p.id === id)
    if (!process || PROCESS_CATALOG[process.kind].protected) return
    setProfile((previous) => ({
      ...previous,
      processes: previous.processes.filter((p) => p.id !== id),
      links: previous.links.filter((link) => link.process_id !== id),
    }))
    setMessage("Usunięto proces i jego połączenia.")
  }
  const linkProcess = profile.processes.find((p) => p.id === newLinkProcess)
  const linkActuator = profile.actuators.find((a) => a.id === newLinkOutput)
  const candidateEffect =
    linkProcess && linkActuator
      ? PROCESS_CATALOG[linkProcess.kind].effects.find(
          (effect) => EFFECT_ROLE[effect] === linkActuator.role
        )
      : undefined
  function addLink() {
    if (!candidateEffect || !canAddLink || !linkProcess || !linkActuator) return
    const created: ProcessLink = {
      process_id: linkProcess.id,
      actuator_id: linkActuator.id,
      effect: candidateEffect,
    }
    if (
      profile.links.some(
        (l) =>
          l.process_id === created.process_id &&
          l.actuator_id === created.actuator_id &&
          l.effect === created.effect
      )
    ) {
      setMessage("To połączenie już istnieje.")
      return
    }
    setProfile((previous) => ({
      ...previous,
      links: [...previous.links, created],
    }))
    setMessage(
      "Dodano powiązanie. Ostateczne żądania muszą przechodzić przez OutputSupervisor."
    )
  }
  function removeLink(index: number) {
    setProfile((previous) => ({
      ...previous,
      links: previous.links.filter((_, i) => i !== index),
    }))
  }
  function changeProfileId(id: string) {
    setProfile((p) => ({ ...p, profile_id: id }))
  }
  function resetProfile() {
    setProfile(createDefaultIpoProfile())
    setImportErrors([])
    setMessage("Przywrócono przykładowy profil Mint IPO v2.")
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
      control: {
        ...previous.control,
        targets: {
          ...previous.control.targets,
          [period]: {
            ...previous.control.targets[period],
            [field]: value,
            ...(field === "co2_enabled" ? { co2_ppm: value ? 900 : 0 } : {}),
          },
        },
      },
    }))
    setMessage(null)
  }
  async function importFile(file: File) {
    const imported = await readIpoDraftFile(file)
    if (!imported.success) {
      setImportErrors(imported.errors)
      setMessage(
        "Import odrzucony. Obsługiwane są wyłącznie profile v2 i jawna migracja v1."
      )
      return
    }
    setProfile(imported.profile)
    setImportErrors([])
    setMessage(
      imported.migrated
        ? "Zaimportowano v1 i jawnie przekonwertowano na szkic IPO v2. Zweryfikuj nowe powiązania."
        : "Zaimportowano szkic IPO v2. Nie wysłano go do kontrolera."
    )
  }
  function downloadDraft() {
    if (!valid) {
      setMessage("Najpierw popraw błędy konfiguracji.")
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
    setMessage(
      "Zapisano szkic IPO v2 na komputer. Urządzenie ESP32-S3 pozostało bez zmian."
    )
  }

  return (
    <AppPage width="wide">
      <AppPageHeader
        title="BloomML · mapa IPO"
        badges={
          <>
            <Badge variant="secondary">Profil v2</Badge>
            <Badge variant="outline">Szkic offline · bez apply</Badge>
          </>
        }
        actions={
          showResearchLinks ? (
            <AppActionRow>
              <Button
                type="button"
                variant="outline"
                onClick={() => navigate(ROUTES.chamber3d)}
              >
                Wizualizacja 3D
              </Button>
              <Button
                type="button"
                variant="ghost"
                onClick={() => navigate(ROUTES.profileV1)}
              >
                Archiwalny profil v1
              </Button>
              <Button
                type="button"
                variant="ghost"
                onClick={() => navigate(ROUTES.legacyV5)}
              >
                Laboratorium v5
              </Button>
            </AppActionRow>
          ) : undefined
        }
      />

      <Tabs defaultValue="devices">
        <AppTabsList>
          <TabsTrigger value="devices">Urządzenia</TabsTrigger>
          <TabsTrigger value="signals">Sygnały</TabsTrigger>
          <TabsTrigger value="outputs">Wyjścia</TabsTrigger>
          <TabsTrigger value="processes">Procesy</TabsTrigger>
          <TabsTrigger value="targets">Cele</TabsTrigger>
          <TabsTrigger value="validation">Profil</TabsTrigger>
        </AppTabsList>
        <IpoDevicesTab
          devices={profile.devices}
          newDriver={newDriver}
          setNewDriver={setNewDriver}
          canAddDevice={canAddDevice}
          addDevice={addDevice}
          changeDevice={changeDevice}
          deviceIsUsed={deviceIsUsed}
          removeDevice={removeDevice}
        />
        <IpoSignalsTab
          signals={profile.signals}
          inputDevices={inputDevices}
          updateSource={updateSource}
        />
        <IpoOutputsTab
          actuators={profile.actuators}
          outputDevices={outputDevices}
          newOutputRole={newOutputRole}
          setNewOutputRole={setNewOutputRole}
          canAddActuator={canAddActuator}
          addActuator={addActuator}
          changeActuator={changeActuator}
          removeActuator={removeActuator}
        />
        <IpoProcessesTab
          processes={profile.processes}
          actuators={profile.actuators}
          links={profile.links}
          newProcessKind={newProcessKind}
          setNewProcessKind={setNewProcessKind}
          canAddProcess={canAddProcess}
          addProcess={addProcess}
          changeProcess={changeProcess}
          removeProcess={removeProcess}
          newLinkProcess={newLinkProcess}
          setNewLinkProcess={setNewLinkProcess}
          newLinkOutput={newLinkOutput}
          setNewLinkOutput={setNewLinkOutput}
          candidateEffect={candidateEffect}
          canAddLink={canAddLink}
          addLink={addLink}
          removeLink={removeLink}
        />
        <IpoTargetsTab
          profileId={profile.profile_id}
          control={profile.control}
          changeProfileId={changeProfileId}
          updateControl={updateControl}
          updateTarget={updateTarget}
        />
        <IpoValidationTab
          profile={profile}
          valid={valid}
          errors={errors}
          warnings={warnings}
          firmwareReadiness={firmwareReadiness}
          message={message}
          importErrors={importErrors}
          inputFile={inputFile}
          downloadDraft={downloadDraft}
          importFile={importFile}
          resetProfile={resetProfile}
        />
      </Tabs>

      <AppPageFooter>
        Źródło: <code>schemas/device-profile.v2.schema.json</code> ·
        <code>docs/CONFIGURATION_FLOW.md</code>. ML Shadow wyłącznie obserwuje.
      </AppPageFooter>
    </AppPage>
  )
}
