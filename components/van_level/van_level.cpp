#include "van_level.h"
#include <string>

namespace esphome::van_level {

using tessera::Font;
namespace ui = tessera::ui;

class VanLevelTile : public tessera::Tile {
 public:
  explicit VanLevelTile(const tessera::Plugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    title_text_ = c.options["title"] | "";
    if (title_text_.empty()) title_text_ = c.name;

    status_ = ui::label(c.parent, Font::TITLE, theme::INK);
    title_ = ui::label(c.parent, Font::BODY, theme::MUTED);
    for (lv_obj_t *label : {status_, title_}) {
      lv_obj_set_width(label, width_);
      lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    }
  }

  void on_tick(uint32_t) override {
    const std::string status = plugin_->text("unavailable");
    Font face = Font::TITLE;
    if (ui::text_width(status, face) > width_) face = Font::BODY;
    ui::set_font(status_, face);
    ui::set_text(status_, status);
    ui::set_text(title_, title_text_);
    const int status_height = ui::line_height(face);
    const int title_height = ui::line_height(Font::BODY);
    const int top = (height_ - status_height - title_height) / 2;
    lv_obj_set_pos(status_, 0, top);
    lv_obj_set_height(status_, status_height);
    lv_obj_set_pos(title_, 0, top + status_height);
    lv_obj_set_height(title_, title_height);
  }

  void on_theme() override {
    ui::set_color(status_, theme::INK);
    ui::set_color(title_, theme::MUTED);
  }

 private:
  const tessera::Plugin *plugin_;
  int width_ = 0, height_ = 0;
  std::string title_text_;
  lv_obj_t *status_{}, *title_{};
};

void VanLevel::setup() {
  add_tile("van_level", [this]() { return new VanLevelTile(this); });
}

}  // namespace esphome::van_level
