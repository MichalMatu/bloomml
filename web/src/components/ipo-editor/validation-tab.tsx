import type { RefObject } from "react"
import {
  AppActionRow,
  AppNavbarActions,
  AppErrorList,
  AppFormField,
  AppStyled,
  AppStack,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import {
  Card,
  CardContent,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import type { IpoProfileV2 } from "@/domain/ipo-profile"
import type { CrowPanelProfileReadiness } from "@/domain/ipo-board-readiness"

export function IpoValidationTab({
  profile,
  valid,
  errors,
  warnings,
  firmwareReadiness,
  changeProfileId,
  importErrors,
  inputFile,
  downloadDraft,
  importFile,
  resetProfile,
  navbar = false,
  activeProfileEvidence,
  storageLabel,
}: {
  navbar?: boolean
  activeProfileEvidence?: string
  storageLabel?: string

  profile: Pick<
    IpoProfileV2,
    "profile_id" | "devices" | "signals" | "actuators" | "links"
  >
  valid: boolean
  errors: string[]
  warnings: string[]
  firmwareReadiness: CrowPanelProfileReadiness
  changeProfileId: (id: string) => void
  importErrors: string[]
  inputFile: RefObject<HTMLInputElement | null>
  downloadDraft: () => void
  importFile: (file: File) => Promise<void>
  resetProfile: () => void
}) {
  return (
    <>
      <Card size={navbar ? "sm" : undefined}>
        <CardHeader>
          <CardTitle>
            {navbar ? "Configuration backup" : "Validation and export"}
          </CardTitle>
          {!navbar && (
            <CardDescription>
              Export v2 or import and migrate v1. This editor prepares a draft.
            </CardDescription>
          )}
        </CardHeader>
        <AppStyled as="CardContent" layout="spaceY4">
          {navbar && storageLabel && (
            <AppStyled as="p" role="status" layout="textXsTextMutedForeground">
              {storageLabel}
            </AppStyled>
          )}
          <AppFormField label="Profile ID" htmlFor="ipo_profile_id">
            <Input
              id="ipo_profile_id"
              value={profile.profile_id}
              onChange={(e) => changeProfileId(e.target.value)}
            />
          </AppFormField>
          <AppStyled layout="gridGap3SmGridCols2">
            {[
              ["Devices", profile.devices.length],
              ...(!navbar ? [["Signal roles", profile.signals.length]] : []),
              ["Outputs", profile.actuators.length],
              ...(!navbar ? [["Links", profile.links.length]] : []),
            ].map(([label, count]) => (
              <AppStyled key={label} layout="flexItemsCenterJustifyBetween">
                <AppStyled as="span" layout="textXsTextMutedForeground">
                  {label}
                </AppStyled>
                <AppStyled as="span" layout="textSmFontSemibold">
                  {count}
                </AppStyled>
              </AppStyled>
            ))}
          </AppStyled>
          {valid ? (
            <AppStyled as="p" layout="textSmFontMedium">
              {navbar
                ? "Valid draft"
                : "Draft structure is valid. This does not qualify hardware control."}
            </AppStyled>
          ) : (
            <AppErrorList errors={errors} />
          )}
          {navbar ? (
            <AppStyled as="p" layout="textSmTextMutedForeground">
              Controller validation is performed by Preview before Apply.
            </AppStyled>
          ) : (
            <AppStack gap="sm">
              <AppStyled as="p" layout="textSmFontSemibold">
                Legacy Mint reference compatibility
              </AppStyled>
              <AppStyled as="p" layout="textSmTextMutedForeground">
                {firmwareReadiness.matchesCurrentFirmware
                  ? "Profile matches the fixed Mint reference mapping."
                  : firmwareReadiness.structurallyValid
                    ? "Valid draft, differs from the fixed Mint reference mapping."
                    : "Draft contains structural errors."}{" "}
                JSON size: {firmwareReadiness.jsonBytes} bytes. Use controller
                Preview for runtime admission.
              </AppStyled>
              {!firmwareReadiness.matchesCurrentFirmware ? (
                <details>
                  <AppStyled
                    as="summary"
                    layout="cursorPointerTextSmFontMedium"
                  >
                    Compatibility issues ({firmwareReadiness.reasons.length})
                  </AppStyled>
                  <AppStyled
                    as="ul"
                    layout="mt2ListDiscSpaceY1Pl5TextSmTextMutedForeground"
                  >
                    {firmwareReadiness.reasons.map((reason) => (
                      <li key={reason}>{reason}</li>
                    ))}
                  </AppStyled>
                </details>
              ) : null}
            </AppStack>
          )}
          {(!navbar || warnings.length > 0) && (
            <AppStyled as="details" layout="spaceY2">
              <AppStyled as="summary" layout="cursorPointerTextSmFontMedium">
                Warnings ({warnings.length})
              </AppStyled>
              <AppStyled
                as="ul"
                layout="mt2ListDiscSpaceY1Pl5TextSmTextMutedForeground"
              >
                {warnings.map((w) => (
                  <li key={w}>{w}</li>
                ))}
              </AppStyled>
            </AppStyled>
          )}
          {!navbar && (
            <AppStyled as="p" layout="textSmTextMutedForeground">
              Profile is not applied. The active firmware retains control and
              safety authority.
            </AppStyled>
          )}
          {navbar ? (
            <AppNavbarActions page="validation">
              <Button
                type="button"
                variant="outline"
                onClick={() => inputFile.current?.click()}
              >
                Import
              </Button>
              <Button type="button" disabled={!valid} onClick={downloadDraft}>
                Export
              </Button>
            </AppNavbarActions>
          ) : (
            <AppActionRow>
              <Button type="button" disabled={!valid} onClick={downloadDraft}>
                Download DeviceProfile v2
              </Button>
              <Button
                type="button"
                variant="outline"
                onClick={() => inputFile.current?.click()}
              >
                Import v2 or migrate v1
              </Button>
            </AppActionRow>
          )}
          <AppActionRow>
            <Button type="button" variant="ghost" onClick={resetProfile}>
              {navbar ? "Reset draft" : "Reset Mint"}
            </Button>
            <input
              ref={inputFile}
              type="file"
              hidden
              accept=".json,application/json"
              onChange={(e) => {
                const file = e.target.files?.[0]
                e.target.value = ""
                if (file) void importFile(file)
              }}
            />
          </AppActionRow>
          <AppErrorList errors={importErrors} />
        </AppStyled>
      </Card>
      {navbar && (
        <Card size="sm">
          <CardHeader>
            <CardTitle>Active configuration</CardTitle>
          </CardHeader>
          <CardContent>
            <AppStack gap="sm">
              <AppStyled as="p" layout="textSmFontMedium">
                {activeProfileEvidence ?? "Unavailable"}
              </AppStyled>
              <AppStyled as="p" layout="textXsTextMutedForeground">
                Firmware readback · draft is not applied
              </AppStyled>
            </AppStack>
          </CardContent>
        </Card>
      )}
    </>
  )
}
