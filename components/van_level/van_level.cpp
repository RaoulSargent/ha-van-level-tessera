#include "van_level.h"
#include "level_logic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace esphome::van_level {

using tessera::Font;
namespace ui = tessera::ui;

namespace {
double number(JsonVariantConst value) {
  if (value.isNull() || value.is<bool>()) return NAN;
  if (value.is<const char *>()) {
    const char *text = value.as<const char *>();
    if (!text || !*text) return NAN;
    char *end = nullptr;
    const double result = strtod(text, &end);
    return end != text && *end == '\0' && std::isfinite(result) ? result : NAN;
  }
  return value.is<double>() ? value.as<double>() : NAN;
}
}  // namespace

class VanLevelTile : public tessera::Tile {
 public:
  explicit VanLevelTile(const tessera::Plugin *) {}

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    wheelbase_ = number(c.options["wheelbase_m"]);
    front_ = number(c.options["front_track_m"]);
    rear_ = number(c.options["rear_track_m"]);
    invert_pitch_ = c.options["invert_pitch"] | false;
    invert_roll_ = c.options["invert_roll"] | false;
    parked_ = c.options["parked_state"] | "parked";
    for (auto &label : labels_) {
      label = ui::label(c.parent, Font::BODY, theme::INK);
      lv_obj_set_width(label, width_);
    }
  }

  void on_state(JsonObjectConst data) override {
    JsonObjectConst entities = data["entities"];
    JsonObjectConst snapshot = entities["snapshot_entity"];
    JsonObjectConst attrs = snapshot["attributes"];
    state_ = snapshot["state"] | "";
    level_ = attrs["van_level_status"] | "";
    calibration_ = attrs["level_calibration_status"] | "";
    van_ = entities["van_state_entity"]["state"] | "";
    timestamp_ = number(attrs["read_started_at"]);
    pitch_ = number(attrs["van_pitch"]);
    roll_ = number(attrs["van_roll"]);
    entity_wheelbase_ = number(entities["wheelbase_entity"]["state"]);
    entity_front_ = number(entities["front_track_entity"]["state"]);
    entity_rear_ = number(entities["rear_track_entity"]["state"]);
    pitch_tolerance_ = number(entities["pitch_tolerance_entity"]["state"]);
    roll_tolerance_ = number(entities["roll_tolerance_entity"]["state"]);
  }

  void on_tick(uint32_t epoch) override {
    const bool current = !state_.empty() && state_ != "unknown" && state_ != "unavailable" && fresh(epoch, timestamp_);
    const double pitch = invert_pitch_ ? -pitch_ : pitch_;
    const double roll = invert_roll_ ? -roll_ : roll_;
    double values[4];
    const bool tolerances_valid = std::isfinite(pitch_tolerance_) && pitch_tolerance_ >= 0 &&
                                  std::isfinite(roll_tolerance_) && roll_tolerance_ >= 0;
    const bool can_lift = current && tolerances_valid && ready(state_.c_str(), level_.c_str(), calibration_.c_str(), van_.c_str(), parked_.c_str()) &&
                          angle_valid(pitch) && angle_valid(roll) &&
                          lifts(std::abs(pitch) <= pitch_tolerance_ ? 0 : pitch,
                                std::abs(roll) <= roll_tolerance_ ? 0 : roll,
                                std::isfinite(entity_wheelbase_) ? entity_wheelbase_ : wheelbase_,
                                std::isfinite(entity_front_) ? entity_front_ : front_,
                                std::isfinite(entity_rear_) ? entity_rear_ : rear_, values);
    char text[9][64]{};
    snprintf(text[0], sizeof(text[0]), "POC / NOT FOR GUIDANCE");
    const char *approx = (level_ == "Level" || level_ == "Not level") ? "" : "~";
    if (current && angle_valid(pitch)) snprintf(text[1], sizeof(text[1]), "Pitch %s%+.1f deg", approx, pitch);
    else snprintf(text[1], sizeof(text[1]), "Pitch unavailable");
    if (current && angle_valid(roll)) snprintf(text[2], sizeof(text[2]), "Roll %s%+.1f deg", approx, roll);
    else snprintf(text[2], sizeof(text[2]), "Roll unavailable");
    snprintf(text[3], sizeof(text[3]), "GPS: %s", van_.empty() || van_ == "unknown" || van_ == "unavailable" ? "unknown" : van_.c_str());
    if (can_lift) {
      const char *names[] = {"FL", "FR", "RL", "RR"};
      for (int i = 0; i < 4; ++i) snprintf(text[4 + i], sizeof(text[4 + i]), "%s %.0f mm", names[i], std::round(values[i] / 10) * 10);
    } else {
      snprintf(text[4], sizeof(text[4]), "Lifts unavailable");
    }
    const int line = ui::line_height(Font::BODY);
    // Keep the warning visible even on a tile too small for readings.
    const bool wrap = ui::text_width(text[0], Font::BODY) > width_;
    const bool warning_fits = !wrap || (height_ >= 2 * line &&
        ui::text_width("POC / NOT FOR", Font::BODY) <= width_ && ui::text_width("GUIDANCE", Font::BODY) <= width_);
    if (can_lift && height_ < (8 + (wrap ? 1 : 0)) * line) {
      snprintf(text[4], sizeof(text[4]), "Lifts: enlarge tile");
      for (int i = 5; i < 8; ++i) text[i][0] = '\0';
    }
    ui::set_text(labels_[0], wrap ? "POC / NOT FOR" : text[0]);
    ui::set_text(labels_[1], wrap ? "GUIDANCE" : text[1]);
    for (int i = 2; i < 9; ++i) ui::set_text(labels_[i], text[i - (wrap ? 1 : 0)]);
    for (int i = 0; i < 9; ++i) {
      if ((i + 1) * line <= height_ && (warning_fits || i < (wrap ? 2 : 1))) {
        lv_obj_clear_flag(labels_[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(labels_[i], 0, i * line);
        lv_obj_set_height(labels_[i], line);
      } else {
        lv_obj_add_flag(labels_[i], LV_OBJ_FLAG_HIDDEN);
      }
    }
  }

  void on_theme() override {
    for (auto *label : labels_) ui::set_color(label, theme::INK);
  }

 private:
  int width_ = 0, height_ = 0;
  lv_obj_t *labels_[9]{};
  tessera::Text state_, level_, calibration_, van_, parked_;
  double timestamp_ = NAN, pitch_ = NAN, roll_ = NAN;
  double wheelbase_ = NAN, front_ = NAN, rear_ = NAN;
  double entity_wheelbase_ = NAN, entity_front_ = NAN, entity_rear_ = NAN;
  double pitch_tolerance_ = NAN, roll_tolerance_ = NAN;
  bool invert_pitch_ = false, invert_roll_ = false;
};

void VanLevel::setup() {
  add_tile("van_level", [this]() { return new VanLevelTile(this); });
}

}  // namespace esphome::van_level
