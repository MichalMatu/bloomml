import type { RefObject } from "react"
import {
  AppActionRow,
  AppErrorList,
  AppFormField,
  AppStyled,
} from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import {
  Card,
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
}: {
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
      <Card>
        <CardHeader>
          <CardTitle>Walidacja i zapis</CardTitle>
          <CardDescription>
            Eksport v2 i jawny import/migracja v1. Firmware posiada NVS i
            readback v2; ten edytor jest offline. Fizyczne apply pozostaje
            niedostępne.
          </CardDescription>
        </CardHeader>
        <AppStyled as="CardContent" layout="spaceY4">
          <AppFormField label="Profil ID" htmlFor="ipo_profile_id">
            <Input
              id="ipo_profile_id"
              value={profile.profile_id}
              onChange={(e) => changeProfileId(e.target.value)}
            />
          </AppFormField>
          <AppStyled as="div" layout="gridGap3MdGridCols4">
            <AppStyled as="div" layout="roundedLgBorderP3">
              <AppStyled as="p" layout="text2xlFontSemibold">
                {profile.devices.length}
              </AppStyled>
              <AppStyled as="p" layout="textXsTextMutedForeground">
                Urządzenia
              </AppStyled>
            </AppStyled>
            <AppStyled as="div" layout="roundedLgBorderP3">
              <AppStyled as="p" layout="text2xlFontSemibold">
                {profile.signals.length}
              </AppStyled>
              <AppStyled as="p" layout="textXsTextMutedForeground">
                Role sygnałów
              </AppStyled>
            </AppStyled>
            <AppStyled as="div" layout="roundedLgBorderP3">
              <AppStyled as="p" layout="text2xlFontSemibold">
                {profile.actuators.length}
              </AppStyled>
              <AppStyled as="p" layout="textXsTextMutedForeground">
                Wyjścia
              </AppStyled>
            </AppStyled>
            <AppStyled as="div" layout="roundedLgBorderP3">
              <AppStyled as="p" layout="text2xlFontSemibold">
                {profile.links.length}
              </AppStyled>
              <AppStyled as="p" layout="textXsTextMutedForeground">
                Powiązania IPO
              </AppStyled>
            </AppStyled>
          </AppStyled>
          {valid ? (
            <AppStyled as="p" layout="textSmFontMedium">
              Graf i dane szkicu: poprawne strukturalnie. To NIE jest
              kwalifikacja do sterowania sprzętem.
            </AppStyled>
          ) : (
            <AppErrorList errors={errors} />
          )}
          <AppStyled as="div" layout="spaceY2RoundedLgBorderP3">
            <AppStyled as="p" layout="textSmFontSemibold">
              Zgodność z obecnym firmware CrowPanel
            </AppStyled>
            <AppStyled as="p" layout="textSmTextMutedForeground">
              {firmwareReadiness.matchesCurrentFirmware
                ? "Profil mieści się w aktualnych możliwościach referencyjnej mapy Mint."
                : firmwareReadiness.structurallyValid
                  ? "Poprawny szkic IPO, niezgodny z aktualnym firmware."
                  : "Szkic zawiera błędy strukturalne."}{" "}
              Rozmiar JSON: {firmwareReadiness.jsonBytes} bajtów. Aktywacja na
              urządzeniu: niedostępna; brak kwalifikowanego apply.
            </AppStyled>
            {!firmwareReadiness.matchesCurrentFirmware ? (
              <details>
                <AppStyled as="summary" layout="cursorPointerTextSmFontMedium">
                  Przyczyny niezgodności ({firmwareReadiness.reasons.length})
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
          </AppStyled>
          <AppStyled as="details" layout="roundedLgBorderP3">
            <AppStyled as="summary" layout="cursorPointerTextSmFontMedium">
              Zastrzeżenia sprzętowe i gotowość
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
          <AppStyled as="p" layout="textSmTextMutedForeground">
            Profil NIE jest zastosowany. Brak danych z fizycznego urządzenia,
            brak potwierdzonych stanów RF433. Zabezpieczenia i wyjścia należą
            nadal wyłącznie do aktywnego firmware.
          </AppStyled>
          <AppActionRow>
            <Button type="button" disabled={!valid} onClick={downloadDraft}>
              Pobierz DeviceProfile v2
            </Button>
            <Button
              type="button"
              variant="outline"
              onClick={() => inputFile.current?.click()}
            >
              Wczytaj v2 lub migruj v1
            </Button>
            <Button type="button" variant="ghost" onClick={resetProfile}>
              Przywróć Mint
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
    </>
  )
}
