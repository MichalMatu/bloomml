import { useState } from "react"
import {
  Pencil,
  Trash2,
  ShieldCheck,
  Thermometer,
  Droplets,
  Wind,
  Sun,
  Leaf,
} from "lucide-react"
import { AppStack, AppStyled } from "@/components/app-chrome"
import { Button } from "@/components/ui/button"
import {
  Card,
  CardHeader,
  CardTitle,
  CardAction,
  CardContent,
} from "@/components/ui/card"
import { Switch } from "@/components/ui/switch"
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
import { PROCESS_CATALOG } from "@/domain/ipo-catalog"
import { ProcessTargetSettings } from "@/components/ipo-editor/targets-tab"
import { processCardSummary } from "@/domain/native-process-summary"
import type { StatusSection } from "@/domain/native-status-view"
import {
  availableProcessOutputs,
  outputLabel,
  processInputs,
} from "@/domain/ipo-process-view"
import type { IpoProfileV2, Process } from "@/domain/ipo-profile"
import { SensorSelect } from "./sensor-select"
import { ProcessInputsEditor } from "./process-inputs-editor"
import type { EditProcessInput } from "./process-inputs-editor"

type Props = {
  profile: IpoProfileV2
  controllerSections: readonly StatusSection[]
  updateControl: (patch: Partial<IpoProfileV2["control"]>) => void
  changeProcess: (id: string, patch: Partial<Process>) => void
  removeProcess: (id: string) => void
  addLink: (process: string, output: string) => boolean
  removeLink: (index: number) => void
  editInput: EditProcessInput
}
const icons = {
  temperature: Thermometer,
  humidity: Droplets,
  co2_safety: ShieldCheck,
  co2_target: Wind,
  light_schedule: Sun,
  circulation: Wind,
  irrigation: Leaf,
}

function ProcessLinks({
  process,
  profile,
  addLink,
  removeLink,
}: { process: Process } & Pick<Props, "profile" | "addLink" | "removeLink">) {
  const [selected, setSelected] = useState("")
  const options = availableProcessOutputs(profile, process)
  const links = profile.links.flatMap((link, index) =>
    link.process_id === process.id ? [{ link, index }] : []
  )
  return (
    <AppStack>
      <AppStyled as="p" layout="textSmFontMedium">
        Outputs
      </AppStyled>
      {links.map(({ link, index }) => {
        const actuator = profile.actuators.find(
          (a) => a.id === link.actuator_id
        )
        return (
          <AppStyled key={index} layout="flexItemsCenterJustifyBetween">
            <span>
              {actuator ? outputLabel(profile, actuator) : "Missing output"}
            </span>
            <Button
              type="button"
              variant="ghost"
              size="icon"
              aria-label={
                "Unlink " +
                (actuator ? outputLabel(profile, actuator) : "missing output")
              }
              onClick={() => removeLink(index)}
            >
              <Trash2 />
            </Button>
          </AppStyled>
        )
      })}
      {!links.length && (
        <AppStyled as="p" layout="textXsTextMutedForeground">
          No output assigned
        </AppStyled>
      )}
      {options.length === 0 && (
        <AppStyled as="p" layout="textXsTextMutedForeground">
          No additional compatible outputs. Configure devices in Output.
        </AppStyled>
      )}
      {options.length > 0 && (
        <AppStyled layout="gridGap3SmGridCols2">
          <SensorSelect
            label="Output"
            value={options.some((a) => a.id === selected) ? selected : ""}
            options={options.map((a) => ({
              value: a.id,
              label: outputLabel(profile, a),
            }))}
            change={setSelected}
          />
          <Button
            disabled={
              !options.some((a) => a.id === selected) ||
              profile.links.length >= 48
            }
            onClick={() => {
              if (addLink(process.id, selected)) setSelected("")
            }}
          >
            Link output
          </Button>
        </AppStyled>
      )}
    </AppStack>
  )
}
function ProcessCard({
  process,
  profile,
  changeProcess,
  removeProcess,
  addLink,
  removeLink,
  editInput,
  controllerSections,
  updateControl,
}: { process: Process } & Props) {
  const definition = PROCESS_CATALOG[process.kind]
  const Icon = icons[process.kind]
  const inputs = processInputs(profile, process)
  const links = profile.links.filter((l) => l.process_id === process.id)
  const configured = inputs.filter((i) => i.sources.length > 0).length
  const summary = processCardSummary(
    process.kind,
    profile.control,
    controllerSections
  )
  return (
    <Card size="sm">
      <CardHeader>
        <CardTitle>
          <AppStyled layout="flexItemsCenterGap2">
            <Icon size={16} />
            <span>{definition.label}</span>
          </AppStyled>
        </CardTitle>
        <CardAction>
          <AppStyled layout="flexItemsCenterGap2">
            <Sheet>
              <SheetTrigger asChild>
                <Button
                  type="button"
                  variant="ghost"
                  size="icon"
                  aria-label={"Edit " + definition.label}
                >
                  <Pencil />
                </Button>
              </SheetTrigger>
              <SheetContent>
                <SheetHeader>
                  <SheetTitle>{definition.label}</SheetTitle>
                  <SheetDescription>Draft configuration only.</SheetDescription>
                </SheetHeader>
                <SheetBody>
                  <AppStack>
                    {definition.protected ? (
                      <>
                        {" "}
                        <AppStyled as="p" layout="textSmFontMedium">
                          Configured inputs
                        </AppStyled>
                        {inputs.map((input) => (
                          <AppStyled
                            key={input.role}
                            layout="flexItemsCenterJustifyBetween"
                          >
                            <span>{input.label}</span>
                            <AppStyled
                              as="span"
                              layout="textSmTextMutedForeground"
                            >
                              {input.sources.join(", ") || "Unassigned"}
                            </AppStyled>
                          </AppStyled>
                        ))}
                      </>
                    ) : (
                      <ProcessInputsEditor
                        profile={profile}
                        process={process}
                        edit={editInput}
                      />
                    )}
                    {(process.kind === "temperature" ||
                      process.kind === "humidity" ||
                      process.kind === "light_schedule" ||
                      process.kind === "co2_target") && (
                      <ProcessTargetSettings
                        scope={process.kind}
                        control={profile.control}
                        updateControl={updateControl}
                      />
                    )}
                    <ProcessLinks
                      process={process}
                      profile={profile}
                      addLink={addLink}
                      removeLink={removeLink}
                    />
                  </AppStack>
                </SheetBody>
                <SheetFooter>
                  <AppStyled as="p" layout="textXsTextMutedForeground">
                    Changes are saved to the shared draft.
                  </AppStyled>
                </SheetFooter>
              </SheetContent>
            </Sheet>
            {!definition.protected && (
              <Button
                type="button"
                variant="ghost"
                size="icon"
                aria-label={"Remove " + definition.label}
                onClick={() => removeProcess(process.id)}
              >
                <Trash2 />
              </Button>
            )}
          </AppStyled>
        </CardAction>
      </CardHeader>
      <CardContent>
        <AppStack gap="sm">
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled
              as="span"
              layout={
                process.kind === "light_schedule"
                  ? "textSmFontSemibold"
                  : "text2xlFontSemibold"
              }
            >
              {summary.reading}
            </AppStyled>
            <AppStyled as="span" layout="textSmFontSemibold">
              {links.length} {links.length === 1 ? "output" : "outputs"}
            </AppStyled>
          </AppStyled>
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled as="span" layout="textXsTextMutedForeground">
              {summary.label}
            </AppStyled>
            {definition.protected && (
              <AppStyled as="span" layout="textXsTextMutedForeground">
                Protected
              </AppStyled>
            )}
            {definition.status === "proposed" && (
              <AppStyled as="span" layout="textXsTextMutedForeground">
                Planned
              </AppStyled>
            )}
          </AppStyled>
          {summary.target && (
            <AppStyled as="p" layout="textXsTextMutedForeground">
              {summary.target}
            </AppStyled>
          )}
          <AppStyled layout="flexItemsCenterJustifyBetween">
            <AppStyled as="span" layout="textXsTextMutedForeground">
              {configured}/{inputs.length} inputs ·{" "}
              {configured === inputs.length ? "Configured" : "Missing"}
            </AppStyled>
            <Switch
              aria-label={"Enable " + definition.label}
              checked={process.enabled}
              disabled={definition.protected}
              onCheckedChange={(enabled) =>
                changeProcess(process.id, { enabled })
              }
            />
          </AppStyled>
        </AppStack>
      </CardContent>
    </Card>
  )
}
export function NativeProcessCards(props: Props) {
  return (
    <AppStyled layout="gridGap3MdGridCols2">
      {props.profile.processes.map((process) => (
        <ProcessCard key={process.id} process={process} {...props} />
      ))}
      {!props.profile.processes.length && <p>No processes configured.</p>}
    </AppStyled>
  )
}
