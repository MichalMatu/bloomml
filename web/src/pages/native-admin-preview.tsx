import { useState } from "react"

import { AppNavigation, AppPage, AppPageHeader, AppStyled, AppMutedText } from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardHeader,
  CardTitle,
  CardDescription,
  CardContent,
} from "@/components/ui/card"
import { NativeSocketsPage } from "@/pages/native-sockets-page"
import { IpoSetupPage } from "@/pages/ipo-setup-page"
import { projectNativeStatus } from "@/domain/native-status-view"

// No admitted device source exists in the offline preview.
const sections = projectNativeStatus(null)

export function NativeAdminPreview() {
  const [page, setPage] = useState<"status" | "sockets" | "ipo">("sockets")
  return (
    <>
      <AppNavigation label="Panel lokalny">
        <Button type="button" variant={page === "status" ? "default" : "outline"}
          aria-pressed={page === "status"} onClick={() => setPage("status")}>
          Status
        </Button>
        <Button type="button" variant={page === "sockets" ? "default" : "outline"}
          aria-pressed={page === "sockets"} onClick={() => setPage("sockets")}>
          Sockets
        </Button>
        <Button type="button" variant={page === "ipo" ? "default" : "outline"}
          aria-pressed={page === "ipo"} onClick={() => setPage("ipo")}>
          Konfiguracja IPO
        </Button>
      </AppNavigation>
      <div hidden={page !== "status"}>
        <AppPage>
          <AppPageHeader title="BloomML"
            badges={<Badge variant="outline">Podgląd offline</Badge>}
            description="Brak połączenia z ESP32-S3. Dane urządzenia są niedostępne." />
          {sections.map((section) => (
            <Card key={section.title}>
              <CardHeader>
                <CardTitle>{section.title}</CardTitle>
                <CardDescription>Brak potwierdzonego odczytu</CardDescription>
              </CardHeader>
              <CardContent>
                <dl>
                  {section.rows.map((field) => (
                    <AppStyled layout="flexItemsCenterJustifyBetweenGap3" key={field.label}>
                      <dt>{field.label}</dt>
                      <dd><AppMutedText>{field.value}</AppMutedText></dd>
                    </AppStyled>
                  ))}
                </dl>
              </CardContent>
            </Card>
          ))}
        </AppPage>
      </div>
      <div hidden={page !== "sockets"}>
        <NativeSocketsPage />
      </div>
      <div hidden={page !== "ipo"}>
        <IpoSetupPage showResearchLinks={false} />
      </div>
    </>
  )
}
