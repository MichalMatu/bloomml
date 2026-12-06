#pragma once

#include "climate/display/DisplayMenu.h"
#include "climate/display/DisplayPresenter.h"
#include "climate/display/DisplayRenderList.h"
#include "climate/display/DisplaySurface.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace growbox::app::climate_io::display {

enum class DisplayViewMode : std::uint8_t {
  Page = 0U,
  Menu,
  RfApproval,
};

enum class DisplayRefreshKind : std::uint8_t {
  None = 0U,
  Partial,
  Full,
};

enum class DisplayRefreshReason : std::uint8_t {
  None = 0U,
  Initial,
  Navigation,
  WarningChanged,
  ContentChanged,
  Requested,
};

struct DisplayRefreshPolicyConfig final {
  // Coalesce routine telemetry changes so an e-ink backend is not refreshed on
  // every runtime tick. Navigation and warning transitions intentionally bypass
  // this interval for operator feedback and safety visibility.
  std::uint64_t minimum_refresh_interval_ms{15'000U};

  // Recommend a full refresh periodically to give concrete e-ink backends a
  // deterministic ghosting-control hook. Zero disables cadence-based full refreshes.
  std::uint16_t full_refresh_every_partial{20U};
};

struct DisplayRuntimeConfig final {
  DisplayPresenterConfig presenter{};
  DisplayRenderGeometry geometry{};
  DisplayRefreshPolicyConfig refresh{};
  bool lab_rf_approval_enabled{false};
};

// A physical UI selection, never an output command or network authority.
struct DisplayRfApproval final {
  std::uint8_t socket{};
  bool on{};
};

struct DisplayRuntimeFrame final {
  DisplayPage page{DisplayPage::Status};
  DisplayViewMode view_mode{DisplayViewMode::Page};
  DisplayPageModel page_model{};
  DisplayRenderList render_list{};
  std::uint64_t approval_revision{};
  DisplayRefreshKind refresh_kind{DisplayRefreshKind::None};
  DisplayRefreshReason refresh_reason{DisplayRefreshReason::None};

  bool refreshRequired() const noexcept {
    return refresh_kind != DisplayRefreshKind::None;
  }
};

namespace detail {

inline bool displayWarningsEqual(const DisplayPageModel& left,
                                 const DisplayPageModel& right) noexcept {
  return left.warning == right.warning && left.warning_mask == right.warning_mask &&
         left.safety_warning_reason_code == right.safety_warning_reason_code;
}

inline bool displayPageModelsEqual(const DisplayPageModel& left,
                                   const DisplayPageModel& right) noexcept {
  if (!displayWarningsEqual(left, right) || left.line_count != right.line_count ||
      std::strcmp(left.title.data(), right.title.data()) != 0) {
    return false;
  }

  for (std::size_t index = 0U; index < left.line_count; ++index) {
    if (std::strcmp(left.lines[index].label.data(), right.lines[index].label.data()) != 0 ||
        std::strcmp(left.lines[index].value.data(), right.lines[index].value.data()) != 0) {
      return false;
    }
  }
  return true;
}

inline bool displayRenderListsEqual(const DisplayRenderList& left,
                                    const DisplayRenderList& right) noexcept {
  if (left.warning != right.warning || left.command_count != right.command_count) {
    return false;
  }

  for (std::size_t index = 0U; index < left.command_count; ++index) {
    const auto& left_command = left.commands[index];
    const auto& right_command = right.commands[index];
    if (left_command.x_px != right_command.x_px || left_command.y_px != right_command.y_px ||
        left_command.max_width_px != right_command.max_width_px ||
        left_command.role != right_command.role ||
        std::strcmp(left_command.text.data(), right_command.text.data()) != 0) {
      return false;
    }
  }
  return true;
}

inline bool displayRuntimeFramesEqual(const DisplayRuntimeFrame& left,
                                      const DisplayRuntimeFrame& right) noexcept {
  return left.page == right.page && left.view_mode == right.view_mode &&
         left.approval_revision == right.approval_revision &&
         left.refresh_kind == right.refresh_kind && left.refresh_reason == right.refresh_reason &&
         displayPageModelsEqual(left.page_model, right.page_model) &&
         displayRenderListsEqual(left.render_list, right.render_list);
}

inline bool elapsedAtLeast(std::uint64_t now_ms, std::uint64_t since_ms,
                           std::uint64_t interval_ms) noexcept {
  if (interval_ms == 0U || now_ms < since_ms) {
    return true;
  }
  return now_ms - since_ms >= interval_ms;
}

} // namespace detail

// Host-testable lifecycle for the read-only operator display. update() only plans
// a refresh. Successful hardware rendering must be acknowledged with
// confirmRendered() before cadence/request state advances. No control/output state
// is mutated here.
class DisplayRuntimeController final {
public:
  explicit DisplayRuntimeController(const DisplayRuntimeConfig& config = {}) noexcept
      : config_(config) {}

  DisplayPage page() const noexcept {
    return navigation_.page();
  }

  DisplayViewMode viewMode() const noexcept {
    return approval_active_ ? DisplayViewMode::RfApproval
           : menu_.active() ? DisplayViewMode::Menu
                            : DisplayViewMode::Page;
  }

  bool menuActive() const noexcept {
    return menu_.active();
  }

  DisplayPage menuSelection() const noexcept {
    return menu_.selectedPage();
  }

  const DisplayRenderGeometry& geometry() const noexcept {
    return config_.geometry;
  }

  bool hasPendingRefresh() const noexcept {
    return pending_refresh_valid_;
  }

  bool handleButtonEvent(const DisplayButtonEvent& event) noexcept {
    bool changed = false;
    approval_pending_ = false;
    if (approval_active_) {
      changed = handleApprovalEvent(event);
    } else if (config_.lab_rf_approval_enabled && !menu_.active() &&
               navigation_.page() == DisplayPage::Outputs && event.button == DisplayButton::Back &&
               event.gesture == DisplayButtonGesture::LongPress && event.timestamp_ms != 0U &&
               nextApprovalRevision()) {
      approval_active_ = true;
      approval_index_ = 0U;
      approval_opened_ms_ = event.timestamp_ms;
      changed = true;
    } else if (event.gesture == DisplayButtonGesture::LongPress) {
      if (event.button == DisplayButton::Ok && !menu_.active()) {
        changed = menu_.open(navigation_.page());
      }
    } else if (menu_.active()) {
      switch (event.button) {
      case DisplayButton::Home:
        changed = menu_.close();
        changed = navigation_.select(DisplayPage::Environment) || changed;
        break;
      case DisplayButton::Back:
        changed = menu_.close();
        break;
      case DisplayButton::Previous:
        changed = menu_.previous();
        break;
      case DisplayButton::Next:
        changed = menu_.next();
        break;
      case DisplayButton::Ok: {
        const DisplayPage selected = menu_.selectedPage();
        changed = menu_.close();
        changed = navigation_.select(selected) || changed;
        break;
      }
      }
    } else {
      changed = navigation_.handle(event.button);
    }

    if (changed) {
      refresh_requested_ = true;
      navigation_refresh_requested_ = true;
      pending_refresh_valid_ = false;
    }
    return changed;
  }

  bool handleButton(DisplayButton button) noexcept {
    return handleButtonEvent({button, DisplayButtonGesture::Press, 0U});
  }

  // Main owner must consume immediately and independently decide whether
  // maintenance and exact command admission permit the selected action.
  bool takeRfApproval(std::uint64_t now_ms, DisplayRfApproval& out) noexcept {
    const bool ready =
        approval_pending_ && now_ms >= approval_event_ms_ && now_ms - approval_event_ms_ <= 2000U;
    approval_pending_ = false;
    if (!ready)
      return false;
    out = approval_selection_;
    return true;
  }

  void requestRefresh(bool full_refresh = false) noexcept {
    refresh_requested_ = true;
    full_refresh_requested_ = full_refresh_requested_ || full_refresh;
    pending_refresh_valid_ = false;
  }

  bool update(const DisplaySnapshot& snapshot, std::uint64_t now_ms,
              DisplayRuntimeFrame& output) noexcept {
    if (approval_active_ &&
        (now_ms < approval_opened_ms_ || now_ms - approval_opened_ms_ >= 60000U)) {
      approval_active_ = false;
      approval_visible_revision_ = 0U;
      navigation_refresh_requested_ = true;
      pending_refresh_valid_ = false;
    }
    output = {};
    output.page = navigation_.page();
    output.view_mode = viewMode();

    DisplayPageModel underlying_page{};
    if (!buildDisplayPage(snapshot, output.page, config_.presenter, underlying_page)) {
      pending_refresh_valid_ = false;
      return false;
    }
    if (approval_active_) {
      output.approval_revision = approval_revision_;
      output.page_model = underlying_page;
      output.page_model.lines = {};
      output.page_model.line_count = 4U;
      std::snprintf(output.page_model.title.data(), output.page_model.title.size(), "RF approval");
      auto& lines = output.page_model.lines;
      std::snprintf(lines[0].label.data(), lines[0].label.size(), "Socket");
      std::snprintf(lines[0].value.data(), lines[0].value.size(), "RF433-%u",
                    static_cast<unsigned>(approval_index_ / 2U + 1U));
      std::snprintf(lines[1].label.data(), lines[1].label.size(), "Action");
      std::snprintf(lines[1].value.data(), lines[1].value.size(), "%s",
                    approval_index_ % 2U ? "ON" : "OFF");
      std::snprintf(lines[2].label.data(), lines[2].label.size(), "OK");
      std::snprintf(lines[2].value.data(), lines[2].value.size(), "Allow one web command");
      std::snprintf(lines[3].label.data(), lines[3].label.size(), "Back");
      std::snprintf(lines[3].value.data(), lines[3].value.size(), "Cancel; prev/next select");
    } else if (menu_.active()) {
      if (!buildDisplayMenuPage(underlying_page, menu_, output.page_model)) {
        pending_refresh_valid_ = false;
        return false;
      }
    } else {
      output.page_model = underlying_page;
    }

    DisplayRenderListSurface surface{config_.geometry, output.render_list};
    if (!renderDisplayPage(output.page_model, surface)) {
      pending_refresh_valid_ = false;
      return false;
    }

    const bool initial = !has_last_frame_;
    const bool warning_changed =
        has_last_frame_ && !detail::displayWarningsEqual(output.page_model, last_page_);
    const bool content_changed =
        initial || !detail::displayPageModelsEqual(output.page_model, last_page_);
    const bool interval_elapsed =
        initial || detail::elapsedAtLeast(now_ms, last_refresh_ms_,
                                          config_.refresh.minimum_refresh_interval_ms);

    DisplayRefreshReason reason = DisplayRefreshReason::None;
    bool force_full = false;

    if (initial) {
      reason = DisplayRefreshReason::Initial;
      force_full = true;
    } else if (warning_changed) {
      reason = DisplayRefreshReason::WarningChanged;
      force_full = true;
    } else if (navigation_refresh_requested_) {
      reason = DisplayRefreshReason::Navigation;
    } else if (full_refresh_requested_) {
      reason = DisplayRefreshReason::Requested;
      force_full = true;
    } else if (refresh_requested_) {
      reason = DisplayRefreshReason::Requested;
    } else if (content_changed && interval_elapsed) {
      reason = DisplayRefreshReason::ContentChanged;
    }

    if (reason == DisplayRefreshReason::None) {
      pending_refresh_valid_ = false;
      return true;
    }

    output.refresh_reason = reason;
    output.refresh_kind = plannedRefreshKind(force_full);
    pending_frame_ = output;
    pending_refresh_valid_ = true;
    return true;
  }

  bool confirmRendered(const DisplayRuntimeFrame& frame, std::uint64_t rendered_at_ms) noexcept {
    if (!pending_refresh_valid_ || !frame.refreshRequired() ||
        !detail::displayRuntimeFramesEqual(frame, pending_frame_)) {
      return false;
    }

    if (approval_active_ && frame.view_mode == DisplayViewMode::RfApproval &&
        frame.approval_revision == approval_revision_ && rendered_at_ms >= approval_opened_ms_) {
      approval_visible_revision_ = approval_revision_;
      approval_rendered_ms_ = rendered_at_ms;
    }
    last_page_ = pending_frame_.page_model;
    last_refresh_ms_ = rendered_at_ms;
    has_last_frame_ = true;

    if (pending_frame_.refresh_kind == DisplayRefreshKind::Full) {
      partial_refreshes_since_full_ = 0U;
    } else if (pending_frame_.refresh_kind == DisplayRefreshKind::Partial &&
               partial_refreshes_since_full_ < UINT16_MAX) {
      ++partial_refreshes_since_full_;
    }

    refresh_requested_ = false;
    full_refresh_requested_ = false;
    navigation_refresh_requested_ = false;
    pending_refresh_valid_ = false;
    return true;
  }

private:
  bool nextApprovalRevision() noexcept {
    approval_visible_revision_ = 0U;
    if (approval_revision_ == std::numeric_limits<std::uint64_t>::max())
      return false;
    ++approval_revision_;
    return true;
  }

  bool handleApprovalEvent(const DisplayButtonEvent& event) noexcept {
    const auto now = event.timestamp_ms;
    if (now == 0U || now < approval_opened_ms_ || now - approval_opened_ms_ >= 60000U ||
        event.button == DisplayButton::Back || event.button == DisplayButton::Home) {
      approval_active_ = false;
      approval_visible_revision_ = 0U;
      return true;
    }
    if (event.gesture != DisplayButtonGesture::Press)
      return false;
    if (event.button == DisplayButton::Previous || event.button == DisplayButton::Next) {
      if (!nextApprovalRevision()) {
        approval_active_ = false;
        return true;
      }
      approval_index_ = static_cast<std::uint8_t>(
          (approval_index_ + (event.button == DisplayButton::Next ? 1U : 5U)) % 6U);
      return true;
    }
    if (event.button != DisplayButton::Ok || pending_refresh_valid_ ||
        approval_visible_revision_ != approval_revision_ || now <= approval_rendered_ms_ ||
        now - approval_rendered_ms_ >= 30000U)
      return false;
    approval_selection_ = {static_cast<std::uint8_t>(approval_index_ / 2U + 1U),
                           approval_index_ % 2U != 0U};
    approval_event_ms_ = now;
    approval_pending_ = true;
    approval_active_ = false;
    approval_visible_revision_ = 0U;
    return true;
  }

  DisplayRefreshKind plannedRefreshKind(bool force_full) const noexcept {
    if (force_full) {
      return DisplayRefreshKind::Full;
    }

    const std::uint16_t cadence = config_.refresh.full_refresh_every_partial;
    if (cadence > 0U && static_cast<std::uint32_t>(partial_refreshes_since_full_) + 1U >= cadence) {
      return DisplayRefreshKind::Full;
    }
    return DisplayRefreshKind::Partial;
  }

  DisplayRuntimeConfig config_{};
  DisplayNavigation navigation_{};
  DisplayMenuState menu_{};
  DisplayRfApproval approval_selection_{};
  std::uint64_t approval_revision_{};
  std::uint64_t approval_visible_revision_{};
  std::uint64_t approval_opened_ms_{};
  std::uint64_t approval_rendered_ms_{};
  std::uint64_t approval_event_ms_{};
  std::uint8_t approval_index_{};
  bool approval_active_{};
  bool approval_pending_{};
  DisplayPageModel last_page_{};
  DisplayRuntimeFrame pending_frame_{};
  std::uint64_t last_refresh_ms_{0U};
  std::uint16_t partial_refreshes_since_full_{0U};
  bool has_last_frame_{false};
  bool refresh_requested_{false};
  bool full_refresh_requested_{false};
  bool navigation_refresh_requested_{false};
  bool pending_refresh_valid_{false};
};

} // namespace growbox::app::climate_io::display
