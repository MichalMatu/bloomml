import { AppStyled, AppMutedText } from "@/components/app-chrome"
import { Card, CardHeader, CardTitle, CardContent } from "@/components/ui/card"
import type { StatusSection } from "@/domain/native-status-view"

export function NativeStatusCards({ sections }: { sections: StatusSection[] }) {
  return (
    <>
      {sections.map((section) => (
        <Card key={section.title}>
          <CardHeader>
            <CardTitle>{section.title}</CardTitle>
          </CardHeader>
          <CardContent>
            <dl>
              {section.rows.map((field) => (
                <AppStyled
                  layout="flexItemsCenterJustifyBetweenGap3"
                  key={field.label}
                >
                  <dt>{field.label}</dt>
                  <dd>
                    <AppMutedText>{field.value}</AppMutedText>
                  </dd>
                </AppStyled>
              ))}
            </dl>
          </CardContent>
        </Card>
      ))}
    </>
  )
}
