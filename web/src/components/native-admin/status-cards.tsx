import { AppStyled, AppMutedText, AppStack } from "@/components/app-chrome"
import { Card, CardHeader, CardTitle, CardContent } from "@/components/ui/card"
import type { StatusSection } from "@/domain/native-status-view"

function StatusRows({ rows }: { rows: StatusSection["rows"] }) {
  return (
    <dl>
      {rows.map((field) => (
        <AppStyled layout="flexItemsCenterJustifyBetweenGap3" key={field.label}>
          <dt>{field.label}</dt>
          <dd>
            <AppMutedText>{field.value}</AppMutedText>
          </dd>
        </AppStyled>
      ))}
    </dl>
  )
}

export function NativeStatusCards({ sections }: { sections: StatusSection[] }) {
  return (
    <>
      {sections.map((section) => (
        <Card key={section.title}>
          <CardHeader>
            <CardTitle>{section.title}</CardTitle>
          </CardHeader>
          <CardContent>
            <AppStack>
              <StatusRows
                rows={section.rows.filter((field) => !field.detail)}
              />
              {section.rows.some((field) => field.detail) && (
                <AppStyled as="details" layout="spaceY2">
                  <AppStyled
                    as="summary"
                    layout="cursorPointerTextSmFontMedium"
                  >
                    Porównanie Rule / Shadow
                  </AppStyled>
                  <StatusRows
                    rows={section.rows.filter((field) => field.detail)}
                  />
                </AppStyled>
              )}
            </AppStack>
          </CardContent>
        </Card>
      ))}
    </>
  )
}
