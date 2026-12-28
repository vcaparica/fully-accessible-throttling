#include "scenes/field_watch.h"

#include <algorithm>
#include <utility>

namespace {
constexpr int64_t kStandsStill = 700;  // Ben sets off a moment after the order
constexpr int64_t kArrived = 250;       // when he stops short of the middle
constexpr int64_t kForgotten = 3000;
constexpr int kOver = 88;             // just out of the field, on the other side
constexpr int kFront = kFieldRows, kFrontLeft = 6, kFrontRight = 22;  // the ground before the field, as one more row

bool inside(Square s) { return s.column >= 0 && s.column < kFieldColumns && s.row >= 0 && s.row < kFieldRows; }
Square moved(Square s, int right, int down) { return {s.column + right, s.row + down}; }
}  // namespace

std::string FieldWatch::ground(Square s, bool inside_a_sentence) const {
  const std::string form = inside_a_sentence ? ".inside" : "";
  for (const auto& [x, y] : field_->bunnies)
    if (nearest_square(x, y) == s) return words_.get("field.bunny" + form);
  const Ground g = field_->ground[s.column][s.row];
  return words_.get((g == Ground::Tracks ? "field.tracks" : g == Ground::Crater ? "field.crater" : "field.untouched") + form);
}

std::string FieldWatch::arrived(Square s) const {
  const auto marked = [&](Square at) { return inside(at) && field_->ground[at.column][at.row] != Ground::Untouched; };
  const bool front = s.row == kFront;
  std::string text = front ? words_.get("field.before") : ground(s) + ".";
  const auto add = [&](const char* key, Square at) { text += " " + words_.get(key, {ground(at, true)}); };
  const Square ahead = moved(s, 0, -1), left = moved(s, -1, 0), right = moved(s, 1, 0);
  if (inside(ahead)) add("field.ahead", ahead);
  if (marked(left) && left != came_from_) add("field.left", left);
  if (marked(right) && right != came_from_) add("field.right", right);
  if (!marked(ahead)) {
    if (marked(moved(s, -1, -1))) add("field.ahead_left", moved(s, -1, -1));
    if (marked(moved(s, 1, -1))) add("field.ahead_right", moved(s, 1, -1));
  }
  return text;
}

std::vector<FieldWatch::News> FieldWatch::update(const std::optional<Field>& now, int64_t at) {
  if (!now || !field_) {
    field_ = now, step_.reset();
    return {};
  }
  const Field was = std::exchange(*field_, *now);
  std::vector<News> news;
  for (int c = 0; c < kFieldColumns; c++)
    for (int r = 0; r < kFieldRows; r++)
      if (now->ground[c][r] == Ground::Crater && was.ground[c][r] != Ground::Crater)
        news.push_back({words_.get("field.explosion", {squares_words(now->ben, middle_of({c, r}), words_)}), "explosion"});
  const auto tell = [&](const char* key) { news.push_back({words_.get(key), ""}); };
  if (now->box_open && !was.box_open) tell("field.box");
  else if (!now->box_open && now->bunnies.size() > was.bunnies.size()) tell("field.put");
  if (now->carried > was.carried && now->bunnies.size() < was.bunnies.size()) tell("field.took");
  if (now->battery && !was.battery) news.push_back({words_.get("field.battery"), "battery"});
  if (step_) {
    if (now->ben != was.ben) step_->since = at;
    // Where he refuses to go he sets a foot, and draws it back.
    const auto [x, y] = middle_of(step_->to);
    const bool in_middle = std::abs(now->ben.first - x) <= 2 && std::abs(now->ben.second - y) <= 1;
    const Square stands = nearest_square(now->ben.first, now->ben.second);
    if (step_->to.row < 0 ? stands.row < 0 : in_middle || (stands == step_->to && at - step_->since >= kArrived)) {
      news.push_back({step_->to.row < 0 ? words_.get("field.over") : arrived(step_->to), "step"});
      step_.reset();
    } else if (!step_->refused && at - step_->since >= kStandsStill) {
      news.push_back({words_.get("field.stays"), "step"});
      step_->refused = true;  // as it seems; he may only be slow to set off
    } else if (at - step_->since >= kForgotten) {
      step_.reset();
    }
  }
  return news;
}

Answer FieldWatch::step(Key key, int64_t at) {
  if (!field_ || (step_ && !step_->refused)) return {};  // one step at a time, so that each has its own word
  const Square from = nearest_square(field_->ben.first, field_->ben.second);
  Square to = moved(from, key == Key::StepRight ? 1 : key == Key::StepLeft ? -1 : 0, key == Key::StepDown ? 1 : key == Key::StepUp ? -1 : 0);
  if (from.row >= kFront && key == Key::StepDown) return {words_.get("field.before")};
  if (from.row > kFront) to = {std::clamp(from.column, kFrontLeft, kFrontRight), kFront};
  const bool front = to.row == kFront && to.column >= kFrontLeft && to.column <= kFrontRight;
  if (!inside(to) && !front && to.row >= 0) return {words_.get("field.edge")};
  came_from_ = from, step_ = Step{to, at};
  return {"", Order{Action::WalkToPoint, middle_of(to).first, to.row < 0 ? kOver : middle_of(to).second}};
}

std::string FieldWatch::now() const {
  if (!field_) return {};
  std::string text;
  const Square ben = nearest_square(field_->ben.first, field_->ben.second);
  std::vector<std::pair<int, Square>> craters, marks;
  for (int c = 0; c < kFieldColumns; c++)
    for (int r = 0; r < kFieldRows; r++) {
      const std::pair at{std::abs(c - ben.column) + std::abs(r - ben.row), Square{c, r}};
      if (field_->ground[c][r] == Ground::Crater) craters.push_back(at);
      if (r == kFieldRows - 1 && field_->ground[c][r] != Ground::Untouched) marks.push_back(at);
    }
  const auto places = [&](std::vector<std::pair<int, Square>>& all) {
    std::ranges::stable_sort(all, {}, &std::pair<int, Square>::first);
    std::string list;
    for (const auto& [away, at] : all) list += (list.empty() ? "" : "; ") + squares_words(field_->ben, middle_of(at), words_);
    return list;
  };
  const auto add = [&](const std::string& more) { text += (text.empty() ? "" : " ") + more; };
  if (const auto s = square_at(field_->ben.first, field_->ben.second)) {
    add(ground(*s) + ".");
    const std::pair<const char*, Square> around[] = {{"field.ahead", moved(*s, 0, -1)}, {"field.behind", moved(*s, 0, 1)}, {"field.left", moved(*s, -1, 0)}, {"field.right", moved(*s, 1, 0)},
                                                     {"field.ahead_left", moved(*s, -1, -1)}, {"field.ahead_right", moved(*s, 1, -1)}};
    for (const auto& [key, at] : around) {
      const bool slanting = &key >= &around[4].first;
      if (inside(at) && (!slanting || field_->ground[at.column][at.row] != Ground::Untouched)) add(words_.get(key, {ground(at, true)}));
    }
    add(s->row > 1 ? words_.get("field.rows", {std::to_string(s->row)}) : words_.get(s->row ? "field.row" : "field.last_row"));
  } else {
    add(ben.row < 0 ? words_.get("field.beyond") : words_.get("field.before"));
    if (ben.row == kFront && inside(moved(ben, 0, -1))) add(words_.get("field.ahead", {ground(moved(ben, 0, -1), true)}));
    if (ben.row >= kFront) add(marks.empty() ? words_.get("field.no_marks") : words_.get("field.marks", {places(marks)}));
  }
  add(craters.empty() ? words_.get("field.none") : words_.get("field.craters", {places(craters)}));
  return text;
}
