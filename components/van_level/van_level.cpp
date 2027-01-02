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
    ground_ = ui::block(c.parent, theme::INSTRUMENT);
    lv_obj_set_size(ground_, width_, height_);
    lv_obj_set_pos(ground_, 0, 0);
    wheelbase_ = number(c.options["wheelbase_m"]);
    front_ = number(c.options["front_track_m"]);
    rear_ = number(c.options["rear_track_m"]);
    invert_pitch_ = c.options["invert_pitch"] | false;
    invert_roll_ = c.options["invert_roll"] | false;
    parked_ = c.options["parked_state"] | "parked";
    for (auto &label : labels_) {
      label = ui::label(ground_, Font::BODY, theme::INSTRUMENT_INK);
      lv_obj_set_width(label, width_);
    }
    for (auto &panel : panels_) {
      panel = ui::block(ground_, theme::INSTRUMENT);
      lv_obj_set_style_border_width(panel, 1, 0);
      lv_obj_set_style_radius(panel, ui::px(6), 0);
      lv_obj_set_style_border_color(panel, ui::color(theme::INSTRUMENT_LINE), 0);
      lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
      lv_obj_move_background(panel);
    }
    lv_obj_set_style_bg_color(panels_[1], lv_color_mix(ui::color(theme::INSTRUMENT_INK), ui::color(theme::INSTRUMENT), 25), 0);
    lv_obj_set_style_bg_color(panels_[2], lv_color_mix(ui::color(theme::INSTRUMENT_INK), ui::color(theme::INSTRUMENT), 25), 0);
    for (auto &label : detail_) {
      label = ui::label(ground_, Font::BODY, theme::INSTRUMENT_MUTED);
      lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    }
    vehicle_ = lv_obj_create(ground_);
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
    const int gap = std::max(2, ui::px(4));
    const int card_min = std::max(ui::text_width("9990 mm", Font::BODY), ui::text_width("Unavailable", Font::BODY)) + 2 * gap;
    const int panel_min = std::max(ui::text_width("Unavailable", Font::BODY), ui::text_width("Front high", Font::BODY)) + 2 * gap;
    const bool graphic = width_ >= std::max(2 * card_min + 8 * gap, 2 * panel_min + gap) &&
                         height_ >= 11 * line + 12 * gap;
    graphic_ = graphic;
    if (graphic) {
      const Font face = width_ >= 2 * (ui::text_width("Unavailable", Font::BODY_LARGE) + 2 * gap) + 8 * gap &&
                        height_ >= 13 * ui::line_height(Font::BODY_LARGE) + 12 * gap ? Font::BODY_LARGE : Font::BODY;
      for (auto *label : labels_) ui::set_font(label, face);
      for (auto *label : detail_) ui::set_font(label, face);
      const int line = ui::line_height(face);
      const auto place = [](lv_obj_t *obj, int x, int y, int w, int h) {
        lv_obj_set_pos(obj, x, y);
        lv_obj_set_size(obj, w, h);
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
      };
      const char *status = !current ? "Unavailable" : can_lift ? (level_ == "Level" ? "Level" : "Not level") : "Lifts unavailable";
      status_tone_ = !can_lift ? tessera::Tone::NORMAL : level_ == "Level" ? tessera::Tone::GOOD : tessera::Tone::BUSY;
      ui::set_fill(panels_[0], status_tone_, theme::INSTRUMENT_LINE);
      ui::set_color(labels_[3], status_tone_ == tessera::Tone::NORMAL ? theme::INSTRUMENT_INK : theme::INSTRUMENT);
      ui::set_text(labels_[0], "Van levelling");
      ui::set_text(labels_[3], status);
      const int pill_w = std::min(width_, ui::text_width(status, face) + 2 * gap);
      const bool same_row = ui::text_width("Van levelling", face) + gap + pill_w <= width_;
      place(labels_[0], 0, gap, same_row ? width_ - pill_w - gap : width_, line);
      const int pill_x = same_row ? width_ - pill_w : 0, pill_y = same_row ? 0 : line + 2 * gap;
      place(panels_[0], pill_x, pill_y, pill_w, line + 2 * gap);
      place(labels_[3], pill_x + gap, pill_y + gap, pill_w - 2 * gap, line);
      const int gps_y = pill_y + line + 3 * gap;
      ui::set_text(labels_[8], text[3]);
      place(labels_[8], 0, gps_y, width_, line);
      const int top = gps_y + line + gap;
      const int panel_w = (width_ - gap) / 2, panel_h = 3 * line + 2 * gap;
      const double angles[] = {pitch, roll};
      const char *axis[] = {"Pitch", "Roll"};
      for (int i = 0; i < 2; ++i) {
        const int x = i ? width_ - panel_w : 0;
        place(panels_[1 + i], x, top, panel_w, panel_h);
        ui::set_text(detail_[i], axis[i]);
        place(detail_[i], x + gap, top + gap, panel_w - 2 * gap, line);
        char value[32];
        const bool valid = current && angle_valid(angles[i]);
        if (valid) snprintf(value, sizeof(value), "%s%+.1f deg", approx, angles[i]);
        else snprintf(value, sizeof(value), "Unavailable");
        ui::set_text(labels_[1 + i], value);
        place(labels_[1 + i], x + gap, top + gap + line, panel_w - 2 * gap, line);
        const char *direction = !valid ? "Unavailable" : angles[i] == 0 ? "Level" :
                                i == 0 ? (angles[i] > 0 ? "Front high" : "Rear high") :
                                         (angles[i] > 0 ? "Left high" : "Right high");
        ui::set_text(detail_[2 + i], direction);
        place(detail_[2 + i], x + gap, top + gap + 2 * line, panel_w - 2 * gap, line);
      }
      const int body_top = top + panel_h + gap, area_h = height_ - body_top;
      const int card_w = std::max(std::max(ui::text_width("9990 mm", face), ui::text_width("Unavailable", face)) + 2 * gap,
                                  (width_ - 8 * gap) / 3);
      const int card_h = (area_h - gap) / 2;
      const int car_w = std::min(width_ - 2 * card_w - 2 * gap, area_h / 2);
      const int car_h = std::min(area_h, car_w * 3);
      const int car_y = body_top + (area_h - car_h) / 2;
      lv_obj_set_pos(vehicle_, (width_ - car_w) / 2, car_y);
      lv_obj_set_size(vehicle_, car_w, car_h);
      lv_obj_clear_flag(vehicle_, LV_OBJ_FLAG_HIDDEN);
      const char *names[] = {"FL", "FR", "RL", "RR"};
      bool wheels_changed = false;
      for (int i = 0; i < 4; ++i) {
        char corner[64];
        const double rounded = can_lift ? std::round(values[i] / 10) * 10 : 0;
        if (can_lift) snprintf(corner, sizeof(corner), "%.0f mm", rounded);
        else snprintf(corner, sizeof(corner), "Unavailable");
        ui::set_text(labels_[4 + i], corner);
        const auto tone = can_lift ? (rounded > 0 ? tessera::Tone::BUSY : tessera::Tone::GOOD) : tessera::Tone::NORMAL;
        wheels_changed |= wheel_tones_[i] != tone;
        wheel_tones_[i] = tone;
        ui::set_tone(labels_[4 + i], wheel_tones_[i], theme::INSTRUMENT_MUTED);
        const int x = i % 2 ? width_ - card_w : 0;
        const int y = i / 2 ? height_ - card_h : body_top;
        place(panels_[3 + i], x, y, card_w, card_h);
        lv_obj_set_style_border_color(panels_[3 + i], ui::tone_color(tone, theme::INSTRUMENT_LINE), 0);
        ui::set_text(detail_[4 + i], names[i]);
        const int text_y = y + (card_h - 2 * line) / 2;
        place(detail_[4 + i], x + gap, text_y, card_w - 2 * gap, line);
        place(labels_[4 + i], x + gap, text_y + line, card_w - 2 * gap, line);
      }
      if (wheels_changed) lv_obj_invalidate(vehicle_);
      return;
    }
    lv_obj_add_flag(vehicle_, LV_OBJ_FLAG_HIDDEN);
    for (auto *panel : panels_) lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    for (auto *label : detail_) lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    for (auto *label : labels_) {
      ui::set_font(label, Font::BODY);
      ui::set_color(label, theme::INSTRUMENT_INK);
    }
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
    lv_obj_set_style_bg_color(ground_, ui::color(theme::INSTRUMENT), 0);
    for (auto *panel : panels_) {
      lv_obj_set_style_bg_color(panel, ui::color(theme::INSTRUMENT), 0);
      lv_obj_set_style_border_color(panel, ui::color(theme::INSTRUMENT_LINE), 0);
    }
    for (auto *label : detail_) ui::set_color(label, theme::INSTRUMENT_MUTED);
    for (auto *label : labels_) ui::set_color(label, theme::INSTRUMENT_INK);
    lv_obj_set_style_bg_color(panels_[1], lv_color_mix(ui::color(theme::INSTRUMENT_INK), ui::color(theme::INSTRUMENT), 25), 0);
    lv_obj_set_style_bg_color(panels_[2], lv_color_mix(ui::color(theme::INSTRUMENT_INK), ui::color(theme::INSTRUMENT), 25), 0);
    if (graphic_) {
      ui::set_fill(panels_[0], status_tone_, theme::INSTRUMENT_LINE);
      ui::set_color(labels_[3], status_tone_ == tessera::Tone::NORMAL ? theme::INSTRUMENT_INK : theme::INSTRUMENT);
      for (int i = 0; i < 4; ++i) {
        ui::set_tone(labels_[4 + i], wheel_tones_[i], theme::INSTRUMENT_MUTED);
        lv_obj_set_style_border_color(panels_[3 + i], ui::tone_color(wheel_tones_[i], theme::INSTRUMENT_LINE), 0);
      }
    }
    lv_obj_invalidate(vehicle_);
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
    auto *self = static_cast<VanLevelTile *>(lv_event_get_user_data(event));
    const auto ink = ui::color(theme::INSTRUMENT_INK), muted = ui::color(theme::INSTRUMENT);
    const int body_x = w / 5, body_w = w - 2 * body_x;
    rect(body_x, 0, body_w, h, body_w / 3, ink);
    rect(body_x + 2, 2, body_w - 4, h - 4, body_w / 3, muted);
    rect(body_x + 2, h / 3, body_w - 4, 2, 0, ink);
    rect(body_x + 2, h * 2 / 3, body_w - 4, 2, 0, ink);
    const int arrow_w = std::max(2, body_w / 12);
    rect(w / 2 - arrow_w / 2, h / 8, arrow_w, h / 8, 0, ink);
    for (int i = 0; i < arrow_w * 2; ++i)
      rect(w / 2 - i, h / 8 + i, 2 * i + 1, 1, 0, ink);
    const int wheel_w = std::max(3, w / 8), wheel_h = std::max(4, h / 6);
    for (int side = 0; side < 2; ++side)
      for (int axle = 0; axle < 2; ++axle)
        rect(side ? w - wheel_w : 0, axle ? h * 3 / 4 - wheel_h / 2 : h / 4 - wheel_h / 2,
             wheel_w, wheel_h, wheel_w / 2,
             lv_obj_get_style_text_color(self->labels_[4 + axle * 2 + side], LV_PART_MAIN));
  }
  int width_ = 0, height_ = 0;
  lv_obj_t *labels_[9]{};
  lv_obj_t *detail_[8]{}, *panels_[7]{}, *ground_ = nullptr;
  lv_obj_t *vehicle_ = nullptr;
  tessera::Tone wheel_tones_[4]{tessera::Tone::NORMAL, tessera::Tone::NORMAL, tessera::Tone::NORMAL, tessera::Tone::NORMAL};
  tessera::Tone status_tone_ = tessera::Tone::NORMAL;
  bool graphic_ = false;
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
