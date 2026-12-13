import type { ReactNode } from "react"
import { IPO_GROUP_LABELS, IPO_SECTION_LABELS } from "@/config/ipo-sections"
import type { IpoGroup, IpoSection } from "@/config/ipo-sections"
import { IpoOutputsTab } from "@/components/ipo-editor/outputs-tab"
import { IpoProcessesTab } from "@/components/ipo-editor/processes-tab"
import { IpoTargetsTab } from "@/components/ipo-editor/targets-tab"
import { IpoValidationTab } from "@/components/ipo-editor/validation-tab"
import { NativeInputCards } from "@/components/native-admin/input-cards"
import { NativeOutputCards } from "@/components/native-admin/output-cards"
import { ProfileApply } from "@/components/native-admin/profile-apply"
import { IpoDevicesTab } from "@/components/ipo-editor/devices-tab"
import { IpoSignalsTab } from "@/components/ipo-editor/signals-tab"
import {
  AppActionRow,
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

import type { StatusSection } from "@/domain/native-status-view"
import { useIpoEditor } from "@/hooks/use-ipo-editor"
import { DRIVER_IDS } from "@/domain/ipo-catalog"
import type { DriverId } from "@/domain/ipo-catalog"
import type { Device } from "@/domain/ipo-profile"

type IpoSetupProps = {
  showResearchLinks?: boolean
  section?: IpoSection
  nativeGroup?: IpoGroup
  liveOverview?: ReactNode
  liveBle?: boolean
  activeProfileEvidence?: string
  controllerSections?: readonly StatusSection[]
  outputMeters?: readonly StatusSection[]
}

export function IpoSetupPage(props: IpoSetupProps = {}) {
  const editor = useIpoEditor(props.showResearchLinks ?? true)
  return <IpoSetupContent {...props} editor={editor} />
}

export function IpoSetupContent({
  showResearchLinks = true,
  section,
  nativeGroup,
  liveOverview,
  liveBle = false,
  activeProfileEvidence,
  controllerSections = [],
  outputMeters = [],
  editor,
}: IpoSetupProps & { editor: ReturnType<typeof useIpoEditor> }) {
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
              ? !showResearchLinks && section === "validation"
                ? "Settings"
                : IPO_SECTION_LABELS[section]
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

      {!showResearchLinks && (
        <div hidden={nativeGroup !== "output" && section !== "validation"}>
          <ProfileApply profile={profile} valid={valid} />
        </div>
      )}

      {message && (
        <AppStyled as="p" role="status" layout="textSmTextMutedForeground">
          {message}
        </AppStyled>
      )}

      {nativeGroup ? (
        <AppStack>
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
              controllerSections={controllerSections}
              activeProfileEvidence={activeProfileEvidence}
            />
          )}
          {nativeGroup === "output" && (
            <>
              <NativeOutputCards
                meters={outputMeters}
                controllerSections={controllerSections}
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
