import type { ReactNode } from "react"
import {
  LayoutDashboard,
  Plug,
  Workflow,
  Cpu,
  Radio,
  PlugZap,
  Target,
  FileCheck,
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

import { IPO_SECTION_LABELS } from "@/config/ipo-sections"
import type { IpoSection } from "@/config/ipo-sections"

export type DashboardPage =
  "status" | "sockets" | "network" | "diagnostics" | IpoSection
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
    label: "Podgląd",
    pages: [
      { id: "status", label: "Dashboard", icon: LayoutDashboard },
      { id: "sockets", label: "Sockets", icon: Plug },
    ],
  },
  {
    label: "Urządzenia · szkic",
    pages: [
      { id: "devices", label: IPO_SECTION_LABELS.devices, icon: Cpu },
      { id: "signals", label: IPO_SECTION_LABELS.signals, icon: Radio },
      { id: "outputs", label: IPO_SECTION_LABELS.outputs, icon: PlugZap },
    ],
  },
  {
    label: "Automatyzacja · szkic",
    pages: [
      { id: "processes", label: IPO_SECTION_LABELS.processes, icon: Workflow },
      { id: "targets", label: IPO_SECTION_LABELS.targets, icon: Target },
    ],
  },
  {
    label: "System",
    pages: [
      { id: "network", label: "Network", icon: Wifi },
      { id: "diagnostics", label: "Diagnostyka", icon: Activity },
      {
        id: "validation",
        label: IPO_SECTION_LABELS.validation,
        icon: FileCheck,
      },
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
}: Omit<DashboardShellProps, "children">) {
  const { isMobile, setOpenMobile } = useSidebar()
  return (
    <Sidebar variant="inset" collapsible="icon">
      <SidebarHeader>
        <SidebarMenu>
          <SidebarMenuItem>
            <SidebarMenuButton
              tooltip="BloomML"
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
        {groups.map((group) => (
          <SidebarGroup key={group.label}>
            <SidebarGroupLabel>{group.label}</SidebarGroupLabel>
            <SidebarMenu>
              {group.pages
                .filter(
                  (item) =>
                    localHttp ||
                    (item.id !== "network" && item.id !== "diagnostics")
                )
                .map((item) => (
                  <SidebarMenuItem key={item.id}>
                    <SidebarMenuButton
                      isActive={page === item.id}
                      aria-pressed={page === item.id}
                      tooltip={item.label}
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
              tooltip="Change theme"
              aria-label="Change theme"
              onClick={onThemeChange}
            >
              <SunMoon />
              <span>Theme: {theme}</span>
            </SidebarMenuButton>
          </SidebarMenuItem>
          {onLogout && (
            <SidebarMenuItem>
              <SidebarMenuButton tooltip="Log out" onClick={onLogout}>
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
  return (
    <TooltipProvider>
      <SidebarProvider>
        <DashboardNavigation {...navigation} />
        <SidebarInset>
          <header className="flex h-12 shrink-0 items-center gap-2 border-b px-4">
            <SidebarTrigger />
            <Separator orientation="vertical" />
          </header>
          {children}
        </SidebarInset>
      </SidebarProvider>
    </TooltipProvider>
  )
}
