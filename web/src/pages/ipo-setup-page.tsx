import { Plus } from "lucide-react"
import {
  Sheet,
  SheetContent,
  SheetHeader,
  SheetTitle,
  SheetDescription,
  SheetBody,
  SheetFooter,
  SheetTrigger,
} from "@/components/ui/sheet"
import { Pick } from "@/components/ipo-editor/pick"
import { option } from "@/components/ipo-editor/select-option"
import { PROCESS_KIND_IDS } from "@/domain/ipo-catalog"
import type { ReactNode } from "react"
import { IPO_GROUP_LABELS, IPO_SECTION_LABELS } from "@/config/ipo-sections"
import type { IpoGroup, IpoSection } from "@/config/ipo-sections"
import { IpoOutputsTab } from "@/components/ipo-editor/outputs-tab"
import { IpoProcessesTab } from "@/components/ipo-editor/processes-tab"
import { IpoTargetsTab } from "@/components/ipo-editor/targets-tab"
import { IpoValidationTab } from "@/components/ipo-editor/validation-tab"
import { NativeInputCards } from "@/components/native-admin/input-cards"
import { NativeProcessCards } from "@/components/native-admin/process-cards"
import { NativeOutputCards } from "@/components/native-admin/output-cards"
import { IpoDevicesTab } from "@/components/ipo-editor/devices-tab"
import { IpoSignalsTab } from "@/components/ipo-editor/signals-tab"
import {
  AppActionRow,
  AppNavbarActions,
  AppPage,
  AppPageFooter,
  AppPageHeader,
  AppTabsList,
  AppStyled,
  AppStack,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Tabs, TabsTrigger, TabsContent } from "@/components/ui/tabs"
import { navigate, ROUTES } from "@/lib/routing"

import { useState } from "react"
import type { StatusSection } from "@/domain/native-status-view"
import { useIpoEditor } from "@/hooks/use-ipo-editor"
import { DRIVER_IDS, PROCESS_CATALOG } from "@/domain/ipo-catalog"
import type { DriverId, ProcessKind } from "@/domain/ipo-catalog"
import type { Device } from "@/domain/ipo-profile"

export function IpoSetupPage({
  showResearchLinks = true,
  section,
  nativeGroup,
  liveOverview,
  liveBle = false,
  activeProfileEvidence,
  controllerSections = [],
}: {
  showResearchLinks?: boolean
  section?: IpoSection
  nativeGroup?: IpoGroup
  liveOverview?: ReactNode
  liveBle?: boolean
  activeProfileEvidence?: string
  controllerSections?: readonly StatusSection[]
} = {}) {
  const {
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
  } = useIpoEditor(showResearchLinks)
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
        hideAdd={nativeGroup === "output"}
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

  const [addProcessOpen, setAddProcessOpen] = useState(false)
  const processChoices = PROCESS_KIND_IDS.filter(
    (id) =>
      !PROCESS_CATALOG[id].protected ||
      !profile.processes.some((p) => p.kind === id)
  )
  const selectedKind = processChoices.includes(newProcessKind)
    ? newProcessKind
    : processChoices[0]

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
        hideAdd={nativeGroup === "output"}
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
        hideAdd={nativeGroup === "processing"}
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
        compact={nativeGroup === "processing"}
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
        navbar={!showResearchLinks}
        activeProfileEvidence={activeProfileEvidence}
        storageLabel={storageLabel}
      />
    ),
  }

  return (
    <AppPage width="wide">
      <AppPageHeader
        title={
          nativeGroup
            ? IPO_GROUP_LABELS[nativeGroup]
            : section
              ? IPO_SECTION_LABELS[section]
              : "BloomML · IPO map"
        }
        actions={
          showResearchLinks ? (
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
                onClick={() => navigate(ROUTES.profileV1)}
              >
                Legacy profile v1
              </Button>
              <Button
                type="button"
                variant="ghost"
                onClick={() => navigate(ROUTES.legacyV5)}
              >
                V5 lab
              </Button>
            </AppActionRow>
          ) : undefined
        }
      />

      {message && (
        <AppStyled as="p" role="status" layout="textSmTextMutedForeground">
          {message}
        </AppStyled>
      )}

      {nativeGroup ? (
        <AppStack>
          {nativeGroup === "processing" && (
            <AppNavbarActions page="processing">
              <Sheet open={addProcessOpen} onOpenChange={setAddProcessOpen}>
                <SheetTrigger asChild>
                  <Button disabled={!canAddProcess}>
                    <Plus />
                    Add process
                  </Button>
                </SheetTrigger>
                <SheetContent>
                  <SheetHeader>
                    <SheetTitle>Add process</SheetTitle>
                    <SheetDescription>Choose a process type.</SheetDescription>
                  </SheetHeader>
                  <SheetBody>
                    <Pick
                      id="navbar_process_kind"
                      label="Process type"
                      value={selectedKind}
                      options={processChoices.map((id) =>
                        option(
                          id,
                          PROCESS_CATALOG[id].label +
                            (PROCESS_CATALOG[id].status === "proposed"
                              ? " · planned"
                              : "")
                        )
                      )}
                      onChange={(value) =>
                        setNewProcessKind(value as ProcessKind)
                      }
                    />
                  </SheetBody>
                  <SheetFooter>
                    <Button
                      disabled={!canAddProcess}
                      onClick={() => {
                        if (addProcess(selectedKind)) setAddProcessOpen(false)
                      }}
                    >
                      Add process
                    </Button>
                  </SheetFooter>
                </SheetContent>
              </Sheet>
            </AppNavbarActions>
          )}
          {nativeGroup !== "output" && liveOverview}
          {nativeGroup === "input" && (
            <NativeInputCards
              profile={profile}
              live={liveBle}
              add={addBleSensor}
              addBoard={addOnboardSensor}
              assignBoard={changeBoardAssignment}
              save={saveSensorSettings}
              remove={removeDevice}
              assign={changeSensorAssignment}
            />
          )}
          {nativeGroup === "processing" && (
            <>
              <NativeProcessCards
                profile={profile}
                controllerSections={controllerSections}
                updateControl={updateControl}
                changeProcess={changeProcess}
                removeProcess={removeProcess}
                addLink={linkProcessOutput}
                removeLink={removeLink}
                editInput={changeProcessInput}
              />
              {panels.targets}
            </>
          )}
          {nativeGroup === "output" && (
            <>
              <NativeOutputCards
                profile={profile}
                save={saveOutputSettings}
                remove={removeDevice}
              />
              {liveOverview}
            </>
          )}
        </AppStack>
      ) : section ? (
        <AppStyled layout="textSm">{panels[section]}</AppStyled>
      ) : (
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
      )}

      {showResearchLinks && (
        <AppPageFooter>
          Source: <code>schemas/device-profile.v2.schema.json</code> · ML Shadow
          is observation only.
        </AppPageFooter>
      )}
    </AppPage>
  )
}
