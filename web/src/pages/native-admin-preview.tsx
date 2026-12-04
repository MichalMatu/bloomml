import { useState } from "react"

import { AppPage, AppPageHeader } from "@/components/app-chrome"
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardHeader,
  CardTitle,
  CardDescription,
  CardContent,
} from "@/components/ui/card"
import { IpoSetupPage } from "@/pages/ipo-setup-page"

const sections = [
  { title: "Czujniki", fields: ["Temperatura", "Wilgotność", "CO₂"] },
  { title: "Proces", fields: ["Tryb", "Decyzja", "Stan zabezpieczeń"] },
  { title: "Wyjścia", fields: ["Żądanie", "Wykonanie", "Odczyt fizyczny"] },
  { title: "Urządzenie", fields: ["Wi-Fi", "SD", "Aktywny profil"] },
] as const

export function NativeAdminPreview() {
  const [page, setPage] = useState<"status" | "ipo">("status")
  return (
    <>
      <nav aria-label="Panel lokalny" className="mx-auto flex w-full max-w-3xl flex-wrap gap-2 px-6 pt-4">
        <Button type="button" variant={page === "status" ? "default" : "outline"}
          aria-pressed={page === "status"} onClick={() => setPage("status")}>
          Status
        </Button>
        <Button type="button" variant={page === "ipo" ? "default" : "outline"}
          aria-pressed={page === "ipo"} onClick={() => setPage("ipo")}>
          Konfiguracja IPO
        </Button>
      </nav>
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
                <dl className="grid gap-3">
                  {section.fields.map((field) => (
                    <div className="flex items-center justify-between gap-4" key={field}>
                      <dt>{field}</dt>
                      <dd className="text-muted-foreground">Niedostępne</dd>
                    </div>
                  ))}
                </dl>
              </CardContent>
            </Card>
          ))}
        </AppPage>
      </div>
      <div hidden={page !== "ipo"}>
        <IpoSetupPage showResearchLinks={false} />
      </div>
    </>
  )
}
