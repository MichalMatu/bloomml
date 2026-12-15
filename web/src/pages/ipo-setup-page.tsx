import type { ReactNode } from "react"
import { IPO_SECTION_LABELS } from "@/config/ipo-sections"
import type { IpoSection } from "@/config/ipo-sections"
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
  AppStyled,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Tabs, TabsTrigger, TabsContent } from "@/components/ui/tabs"
import { navigate, ROUTES } from "@/lib/routing"

import { useIpoEditor } from "@/hooks/use-ipo-editor"
import { DRIVER_IDS } from "@/domain/ipo-catalog"
import type { DriverId } from "@/domain/ipo-catalog"
import type { Device } from "@/domain/ipo-profile"

// Standalone research editor only. The ESP product composes its real
// input/output cards directly and never constructs these graph tabs.
export function IpoSetupPage() {
  const editor = useIpoEditor(true)
  const {
    profile,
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
    removeActuator,
    addProcess,
    removeProcess,
    candidateEffect,
    addLink,
    removeLink,
    changeProfileId,
    resetProfile,
    updateControl,
    updateTarget,
    importFile,
    downloadDraft,
  } = editor
  // One draft owner, different compositions; do not fork the profile or its actions.

  function devicePanel(
    devices: readonly Device[],
    driverIds: readonly DriverId[] = DRIVER_IDS,
    title?: string
  ) {
    const driver = driverIds.includes(newDriver)
      ? newDriver
      : (driverIds[0] ?? newDriver)
    return (
      <IpoDevicesTab
        devices={devices}
        driverIds={driverIds}
        title={title}
        newDriver={driver}
        setNewDriver={setNewDriver}
        canAddDevice={canAddDevice}
        addDevice={() => addDevice(driver)}
        changeDevice={changeDevice}
        deviceIsUsed={deviceIsUsed}
        removeDevice={removeDevice}
      />
    )
  }

  const panels: Record<IpoSection, ReactNode> = {
    devices: devicePanel(profile.devices),
    signals: (
      <IpoSignalsTab
        signals={profile.signals}
        inputDevices={inputDevices}
        updateSource={updateSource}
      />
    ),
    outputs: (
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
    ),
    processes: (
      <IpoProcessesTab
        processes={profile.processes}
        actuators={profile.actuators}
        links={profile.links}
        newProcessKind={newProcessKind}
        setNewProcessKind={setNewProcessKind}
        canAddProcess={canAddProcess}
        addProcess={() => addProcess()}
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
    ),
    targets: (
      <IpoTargetsTab
        control={profile.control}
        updateControl={updateControl}
        updateTarget={updateTarget}
      />
    ),
    validation: (
      <IpoValidationTab
        profile={profile}
        valid={valid}
        errors={errors}
        warnings={warnings}
        firmwareReadiness={firmwareReadiness}
        changeProfileId={changeProfileId}
        importErrors={importErrors}
        inputFile={inputFile}
        downloadDraft={downloadDraft}
        importFile={importFile}
        resetProfile={resetProfile}
      />
    ),
  }

  return (
    <AppPage width="wide">
      <AppPageHeader
        title="BloomML · IPO map"
        actions={
          <AppActionRow>
            <Button
              type="button"
              variant="outline"
              onClick={() => navigate(ROUTES.chamber3d)}
            >
              3D view
            </Button>
            <Button
              type="button"
              variant="ghost"
              onClick={() => navigate(ROUTES.legacyV5)}
            >
              V5 lab
            </Button>
          </AppActionRow>
        }
      />

      {message && (
        <AppStyled as="p" role="status" layout="textSmTextMutedForeground">
          {message}
        </AppStyled>
      )}

      {
        <Tabs defaultValue="devices">
          <AppTabsList>
            {Object.entries(IPO_SECTION_LABELS).map(([id, label]) => (
              <TabsTrigger key={id} value={id}>
                {label}
              </TabsTrigger>
            ))}
          </AppTabsList>
          {Object.entries(panels).map(([id, panel]) => (
            <TabsContent key={id} value={id}>
              {panel}
            </TabsContent>
          ))}
        </Tabs>
      }

      <AppPageFooter>
        Source: <code>schemas/device-profile.v2.schema.json</code> · ML Shadow
        is observation only.
      </AppPageFooter>
    </AppPage>
  )
}
