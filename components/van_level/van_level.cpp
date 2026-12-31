#include "van_level.h"
#include "level_logic.h"
#include <algorithm>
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
    vehicle_ = lv_obj_create(c.parent);
    lv_obj_remove_style_all(vehicle_);
    lv_obj_remove_flag(vehicle_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(vehicle_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(vehicle_, draw_vehicle, LV_EVENT_DRAW_MAIN, this);
    lv_obj_add_flag(vehicle_, LV_OBJ_FLAG_HIDDEN);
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
    snprintf(text[0], sizeof(text[0]), "Van levelling");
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
    const bool wrap = ui::text_width(text[0], Font::BODY) > width_;
    const bool warning_fits = !wrap || (height_ >= 2 * line &&
        ui::text_width("Van", Font::BODY) <= width_ && ui::text_width("levelling", Font::BODY) <= width_);
    const bool graphic = !wrap && width_ >= 2 * ui::text_width("RR 9990 mm", Font::BODY) + 48 &&
                         height_ >= 9 * line;
    if (graphic) {
      ui::set_text(labels_[0], text[0]);
      ui::set_text(labels_[1], text[1]);
      ui::set_text(labels_[2], text[2]);
      ui::set_text(labels_[3], text[3]);
      for (int i = 0; i < 4; ++i) {
        lv_obj_set_width(labels_[i], width_);
        lv_obj_set_pos(labels_[i], 0, i * line);
        lv_obj_set_height(labels_[i], line);
        lv_obj_clear_flag(labels_[i], LV_OBJ_FLAG_HIDDEN);
      }
      const int top = 4 * line, area_h = height_ - top;
      const int car_w = std::min(width_ / 4, area_h / 2);
      const int car_h = std::min(area_h, car_w * 3);
      const int car_y = top + (area_h - car_h) / 2;
      lv_obj_set_pos(vehicle_, (width_ - car_w) / 2, car_y);
      lv_obj_set_size(vehicle_, car_w, car_h);
      lv_obj_clear_flag(vehicle_, LV_OBJ_FLAG_HIDDEN);
      const char *names[] = {"FL", "FR", "RL", "RR"};
      for (int i = 0; i < 4; ++i) {
        char corner[64];
        if (can_lift) snprintf(corner, sizeof(corner), "%s %.0f mm", names[i], std::round(values[i] / 10) * 10);
        else snprintf(corner, sizeof(corner), "%s n/a", names[i]);
        ui::set_text(labels_[4 + i], corner);
        const int col_w = (width_ - car_w) / 2 - 4;
        lv_obj_set_width(labels_[4 + i], col_w);
        lv_obj_set_pos(labels_[4 + i], i % 2 ? width_ - col_w : 0,
                       car_y + (i / 2 ? car_h * 3 / 4 : car_h / 4) - line / 2);
        lv_obj_set_height(labels_[4 + i], line);
        lv_obj_clear_flag(labels_[4 + i], LV_OBJ_FLAG_HIDDEN);
      }
      lv_obj_add_flag(labels_[8], LV_OBJ_FLAG_HIDDEN);
      return;
    }
    lv_obj_add_flag(vehicle_, LV_OBJ_FLAG_HIDDEN);
    for (auto *label : labels_) lv_obj_set_width(label, width_);
    if (can_lift && height_ < (8 + (wrap ? 1 : 0)) * line) {
      snprintf(text[4], sizeof(text[4]), "Lifts: enlarge tile");
      for (int i = 5; i < 8; ++i) text[i][0] = '\0';
    }
    ui::set_text(labels_[0], wrap ? "Van" : text[0]);
    ui::set_text(labels_[1], wrap ? "levelling" : text[1]);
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
  static void draw_vehicle(lv_event_t *event) {
    auto *obj = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    const int w = lv_obj_get_width(obj), h = lv_obj_get_height(obj);
    auto rect = [&](int x, int y, int rw, int rh, int radius, lv_color_t color) {
      lv_draw_rect_dsc_t d;
      lv_draw_rect_dsc_init(&d);
      d.bg_color = color;
      d.bg_opa = LV_OPA_COVER;
      d.radius = radius;
      lv_area_t box{area.x1 + x, area.y1 + y, area.x1 + x + rw - 1, area.y1 + y + rh - 1};
      lv_draw_rect(lv_event_get_layer(event), &d, &box);
    };
    const auto ink = ui::color(theme::INK), muted = ui::color(theme::MUTED);
    const int body_x = w / 5, body_w = w - 2 * body_x;
    rect(body_x, 0, body_w, h, body_w / 3, ink);
    rect(body_x + 2, 2, body_w - 4, h - 4, body_w / 3, muted);
    rect(body_x + body_w / 5, h / 8, body_w * 3 / 5, h / 5, body_w / 8, ink);
    const int wheel_w = std::max(3, w / 8), wheel_h = std::max(4, h / 6);
    for (int side = 0; side < 2; ++side)
      for (int axle = 0; axle < 2; ++axle)
        rect(side ? w - wheel_w : 0, axle ? h * 3 / 4 - wheel_h / 2 : h / 4 - wheel_h / 2,
             wheel_w, wheel_h, wheel_w / 2, ink);
  }
  int width_ = 0, height_ = 0;
  lv_obj_t *labels_[9]{};
  lv_obj_t *vehicle_ = nullptr;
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
