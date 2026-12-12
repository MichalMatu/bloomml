import { AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardDescription,
  CardHeader,
  CardTitle,
} from "@/components/ui/card"
import { Switch } from "@/components/ui/switch"
import {
  EFFECT_LABELS,
  OUTPUT_ROLES,
  PROCESS_CATALOG,
  PROCESS_KIND_IDS,
} from "@/domain/ipo-catalog"
import type { Effect, ProcessKind } from "@/domain/ipo-catalog"
import type { Actuator, Process, ProcessLink } from "@/domain/ipo-profile"
import { Pick } from "./pick"
import { option } from "./select-option"

export function IpoProcessesTab({
  processes,
  actuators,
  links,
  newProcessKind,
  setNewProcessKind,
  canAddProcess,
  addProcess,
  changeProcess,
  removeProcess,
  newLinkProcess,
  setNewLinkProcess,
  newLinkOutput,
  setNewLinkOutput,
  candidateEffect,
  canAddLink,
  addLink,
  removeLink,
  hideAdd = false,
}: {
  hideAdd?: boolean
  processes: readonly Process[]
  actuators: readonly Actuator[]
  links: readonly ProcessLink[]
  newProcessKind: ProcessKind
  setNewProcessKind: (kind: ProcessKind) => void
  canAddProcess: boolean
  addProcess: () => void
  changeProcess: (id: string, patch: Partial<Process>) => void
  removeProcess: (id: string) => void
  newLinkProcess: string
  setNewLinkProcess: (id: string) => void
  newLinkOutput: string
  setNewLinkOutput: (id: string) => void
  candidateEffect: Effect | undefined
  canAddLink: boolean
  addLink: () => void
  removeLink: (index: number) => void
}) {
  return (
    <>
      <Card>
        <CardHeader>
          <CardTitle>Processes and links</CardTitle>
          <CardDescription>
            Multiple processes can request one output. The arbiter combines
            compatible requests; Safety and OutputSupervisor retain authority.
            ML Shadow does not issue commands.
          </CardDescription>
        </CardHeader>
        <AppStyled as="CardContent" layout="spaceY4">
          <AppStyled as="div" layout="gridGap2LgGridCols2">
            {processes.map((p) => {
              const definition = PROCESS_CATALOG[p.kind]
              return (
                <AppStyled
                  key={p.id}
                  as="div"
                  layout="flexItemsCenterJustifyBetweenGap3RoundedLgBorderP3"
                >
                  <div>
                    <AppStyled as="p" layout="textSmFontMedium">
                      {definition.label}
                    </AppStyled>
                    <AppStyled as="p" layout="textXsTextMutedForeground">
                      {p.id} · {definition.status}{" "}
                      {definition.protected ? "· protected" : ""}
                    </AppStyled>
                  </div>
                  <AppStyled as="div" layout="flexItemsCenterGap2">
                    <Switch
                      aria-label={"Process: " + p.id}
                      checked={p.enabled}
                      disabled={definition.protected}
                      onCheckedChange={(enabled) =>
                        changeProcess(p.id, { enabled })
                      }
                    />
                    {!definition.protected ? (
                      <Button
                        type="button"
                        variant="ghost"
                        onClick={() => removeProcess(p.id)}
                      >
                        Remove
                      </Button>
                    ) : null}
                  </AppStyled>
                </AppStyled>
              )
            })}
          </AppStyled>
          {!hideAdd && (
            <AppStyled as="div" layout="flexFlexWrapItemsEndGap3">
              <AppStyled as="div" layout="minW48Flex1">
                <Pick
                  id="new_process_kind"
                  label="Process type"
                  value={newProcessKind}
                  options={PROCESS_KIND_IDS.map((id) =>
                    option(
                      id,
                      PROCESS_CATALOG[id].label +
                        (PROCESS_CATALOG[id].status === "proposed"
                          ? " · planned"
                          : "")
                    )
                  )}
                  onChange={(value) => setNewProcessKind(value as ProcessKind)}
                />
              </AppStyled>
              <Button
                type="button"
                disabled={!canAddProcess}
                onClick={addProcess}
              >
                Add process
              </Button>
            </AppStyled>
          )}
          <AppStyled as="div" layout="spaceY2">
            <AppStyled as="p" layout="fontSemibold">
              Links
            </AppStyled>
            {links.map((link, index) => (
              <AppStyled
                key={index}
                as="div"
                layout="flexItemsCenterJustifyBetweenGap3RoundedLgBorderPx3Py2"
              >
                <AppStyled as="p" layout="textSm">
                  <strong>
                    {processes.find((p) => p.id === link.process_id)?.id ??
                      link.process_id}
                  </strong>
                  {" → "}
                  {EFFECT_LABELS[link.effect]}
                  {" → "}
                  <strong>
                    {actuators.find((a) => a.id === link.actuator_id)?.id ??
                      link.actuator_id}
                  </strong>
                </AppStyled>
                <Button
                  type="button"
                  variant="ghost"
                  onClick={() => removeLink(index)}
                >
                  Remove
                </Button>
              </AppStyled>
            ))}
          </AppStyled>
          <AppStyled
            as="div"
            layout="gridItemsEndGap3LgGridColsCustom1fr1frAuto"
          >
            <Pick
              id="link_process"
              label="Processing"
              value={newLinkProcess}
              options={processes.map((p) =>
                option(p.id, PROCESS_CATALOG[p.kind].label)
              )}
              onChange={setNewLinkProcess}
            />
            <Pick
              id="link_output"
              label="Output"
              value={newLinkOutput}
              options={actuators.map((a) =>
                option(a.id, a.id + " · " + OUTPUT_ROLES[a.role])
              )}
              onChange={setNewLinkOutput}
            />
            <Button
              type="button"
              disabled={!candidateEffect || !canAddLink}
              onClick={addLink}
            >
              {candidateEffect
                ? "Link: " + EFFECT_LABELS[candidateEffect]
                : "Incompatible"}
            </Button>
          </AppStyled>
        </AppStyled>
      </Card>
    </>
  )
}
