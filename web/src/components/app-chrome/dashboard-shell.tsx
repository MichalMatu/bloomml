import { useRef, useState } from "react"
import { NavbarContext } from "./navbar-context"
import type { ReactNode } from "react"
import {
  ChartNoAxesCombined,
  ShieldCheck,
  Workflow,
  Cpu,
  PlugZap,
  Settings,
  Activity,
  Wifi,
  SunMoon,
  LogOut,
  Sprout,
} from "lucide-react"

import {
  Sidebar,
  SidebarContent,
  SidebarFooter,
  SidebarGroup,
  SidebarGroupLabel,
  SidebarHeader,
  SidebarInset,
  SidebarMenu,
  SidebarMenuButton,
  SidebarMenuItem,
  SidebarProvider,
  SidebarTrigger,
  useSidebar,
} from "@/components/ui/sidebar"
import { Separator } from "@/components/ui/separator"
import { TooltipProvider } from "@/components/ui/tooltip"

import { IPO_GROUP_LABELS } from "@/config/ipo-sections"
import type { IpoGroup } from "@/config/ipo-sections"

export type DashboardPage =
  | "status"
  | "datalogger"
  | "safety"
  | "network"
  | "diagnostics"
  | "validation"
  | IpoGroup
type DashboardShellProps = {
  page: DashboardPage
  onNavigate: (page: DashboardPage) => void
  localHttp: boolean
  theme: string
  onThemeChange: () => void
  onLogout?: () => void
  children: ReactNode
}

const groups = [
  {
    label: "",
    pages: [
      { id: "datalogger", label: "Datalogger", icon: ChartNoAxesCombined },
    ],
  },
  {
    label: "Configuration",
    pages: [
      { id: "input", label: IPO_GROUP_LABELS.input, icon: Cpu },
      { id: "output", label: IPO_GROUP_LABELS.output, icon: PlugZap },
    ],
  },
  {
    label: "Control",
    pages: [
      { id: "processing", label: IPO_GROUP_LABELS.processing, icon: Workflow },
      { id: "safety", label: "Safety", icon: ShieldCheck },
    ],
  },
  {
    label: "System",
    pages: [
      { id: "network", label: "Network", icon: Wifi },
      { id: "diagnostics", label: "Diagnostics", icon: Activity },
      { id: "validation", label: "Settings", icon: Settings },
    ],
  },
] as const

function DashboardNavigation({
  page,
  onNavigate,
  localHttp,
  theme,
  onThemeChange,
  onLogout,
  onMobileCloseAutoFocus,
}: Omit<DashboardShellProps, "children"> & {
  onMobileCloseAutoFocus: (event: Event) => void
}) {
  const { isMobile, state, setOpenMobile } = useSidebar()
  const showTooltip = !isMobile && state === "collapsed"
  return (
    <Sidebar
      variant="inset"
      collapsible="icon"
      onMobileCloseAutoFocus={onMobileCloseAutoFocus}
    >
      <SidebarHeader>
        <SidebarMenu>
          <SidebarMenuItem>
            <SidebarMenuButton
              tooltip={showTooltip ? "BloomML" : undefined}
              aria-label="BloomML"
              isActive={page === "status"}
              aria-pressed={page === "status"}
              onClick={() => {
                onNavigate("status")
                if (isMobile) setOpenMobile(false)
              }}
            >
              <Sprout />
              <span>BloomML</span>
            </SidebarMenuButton>
          </SidebarMenuItem>
        </SidebarMenu>
      </SidebarHeader>
      <SidebarContent>
        {groups
          .filter((group) => localHttp || group.label !== "")
          .map((group) => (
            <SidebarGroup key={group.label}>
              {group.label && (
                <SidebarGroupLabel>{group.label}</SidebarGroupLabel>
              )}
              <SidebarMenu>
                {group.pages
                  .filter(
                    (item) =>
                      localHttp ||
                      (item.id !== "network" &&
                        item.id !== "diagnostics" &&
                        item.id !== "datalogger")
                  )
                  .map((item) => (
                    <SidebarMenuItem key={item.id}>
                      <SidebarMenuButton
                        isActive={page === item.id}
                        aria-pressed={page === item.id}
                        tooltip={showTooltip ? item.label : undefined}
                        aria-label={item.label}
                        onClick={() => {
                          onNavigate(item.id)
                          if (isMobile) setOpenMobile(false)
                        }}
                      >
                        <item.icon />
                        <span>{item.label}</span>
                      </SidebarMenuButton>
                    </SidebarMenuItem>
                  ))}
              </SidebarMenu>
            </SidebarGroup>
          ))}
      </SidebarContent>
      <SidebarFooter>
        <SidebarMenu>
          <SidebarMenuItem>
            <SidebarMenuButton
              tooltip={showTooltip ? "Change theme" : undefined}
              aria-label="Change theme"
              onClick={onThemeChange}
            >
              <SunMoon />
              <span>Theme: {theme}</span>
            </SidebarMenuButton>
          </SidebarMenuItem>
          {onLogout && (
            <SidebarMenuItem>
              <SidebarMenuButton
                tooltip={showTooltip ? "Log out" : undefined}
                aria-label="Log out"
                onClick={onLogout}
              >
                <LogOut />
                <span>Log out</span>
              </SidebarMenuButton>
            </SidebarMenuItem>
          )}
        </SidebarMenu>
      </SidebarFooter>
    </Sidebar>
  )
}

// Adapted dashboard-01 composition: official SidebarProvider, inset and trigger.
// Existing screen content and theme stay unchanged during shell migration.
export function AppDashboardShell({
  children,
  ...navigation
}: DashboardShellProps) {
  const triggerRef = useRef<HTMLButtonElement>(null)
  const [actionTarget, setActionTarget] = useState<HTMLDivElement | null>(null)
  let title: string = navigation.page === "status" ? "Dashboard" : "BloomML"
  for (const group of groups)
    for (const item of group.pages)
      if (item.id === navigation.page) title = item.label
  return (
    <TooltipProvider>
      <SidebarProvider>
        <DashboardNavigation
          {...navigation}
          onMobileCloseAutoFocus={(event) => {
            if (triggerRef.current) {
              event.preventDefault()
              triggerRef.current.focus()
            }
          }}
        />
        <SidebarInset>
          <header className="sticky top-0 z-30 flex min-h-12 shrink-0 flex-wrap items-center gap-2 border-b bg-background px-4 py-2">
            <SidebarTrigger ref={triggerRef} />
            <Separator orientation="vertical" />
            <h1 className="min-w-0 flex-1 truncate text-base font-semibold">
              {title}
            </h1>
            <div
              ref={setActionTarget}
              className="ml-auto flex flex-wrap items-center justify-end gap-2"
            />
          </header>
          <NavbarContext.Provider
            value={{ page: navigation.page, title, target: actionTarget }}
          >
            {children}
          </NavbarContext.Provider>
        </SidebarInset>
      </SidebarProvider>
    </TooltipProvider>
  )
}
