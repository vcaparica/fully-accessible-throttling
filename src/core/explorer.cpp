#include "core/explorer.h"

#include <algorithm>
#include <utility>

#include "core/field.h"
#include "core/place_words.h"

void Explorer::update(int room, std::vector<Thing> things, std::vector<int> carried, int ben_x, int ben_y) {
  // The game has such spots for itself: pointing at them does nothing. tools/check_names.py finds a real thing without a name.
  std::erase_if(things, [&](const Thing& t) { return !t.is_exit && !t.step_on && t.english.empty() && t.click == Thing::Click::No && !names_.of(t.id, t.english); });
  const bool clicks = !things.empty() && things[0].click != Thing::Click::No;
  if (!clicks) std::ranges::stable_sort(things, {}, &Thing::middle);
  bool new_page = false;
  const bool anew = room != room_ || clicks != close_up();
  if (!clicks && !anew) {
    const auto now = std::ranges::find(things, chosen_.value_or(0), &Thing::id), before = std::ranges::find(things_, chosen_.value_or(0), &Thing::id);
    if (now != things.end() && before != things_.end() && now->look != before->look && names_.of(*now) != names_.of(*before)) news_ = names_.of(*now);
  }
  if (clicks && !anew) {
    const auto words = [](const Thing& t) { return std::pair(t.id, t.english); };
    new_page = !std::ranges::equal(things, things_, {}, words, words);
    const auto now = std::ranges::find(things, chosen_.value_or(0), &Thing::id), before = std::ranges::find(things_, chosen_.value_or(0), &Thing::id);
    if (now != things.end() && before != things_.end() && now->value && now->value != before->value) news_ = std::to_string(*now->value);
  }
  things_ = std::move(things);
  carried_ = std::move(carried);
  ben_x_ = ben_x;
  ben_y_ = ben_y;
  if (using_ && std::ranges::find(carried_, *using_) == carried_.end()) using_.reset();
  if (anew) {
    if (left_by_ && room != room_) leads_to_[*left_by_] = {room, clicks};
    room_ = room;
    left_by_.reset();
    using_.reset();
    list_open_ = false;
    news_.clear();
    choose({});
  }
  if (new_page) {
    choose({});
    news_ = entries()[0].text() + ". " + how_many();
  }
  if (list_open_ && carried_.empty()) {
    list_open_ = false;
    choose({});
  }
  if (instead_ && !index()) choose(*instead_);
  if (const auto at = index()) place_ = *at;
}

void Explorer::choose(std::optional<int> id) {
  chosen_ = id;
  instead_.reset();
  action_ = 0;
}

void Explorer::point_at(int id) {
  if (busy() || std::ranges::find(things_, id, &Thing::id) == things_.end()) return;
  const auto before = chosen_;
  choose(id);
  if (before != chosen_) instead_ = before;
  if (const auto at = index()) place_ = *at, chosen_name_ = entries()[place_].name;
}

std::optional<size_t> Explorer::index() const {
  if (!chosen_) return {};
  if (list_open_) {
    const auto it = std::ranges::find(carried_, *chosen_);
    return it == carried_.end() ? std::nullopt : std::optional<size_t>(it - carried_.begin());
  }
  const auto it = std::ranges::find(things_, *chosen_, &Thing::id);
  return it == things_.end() ? std::nullopt : std::optional<size_t>(it - things_.begin());
}

std::vector<Explorer::Entry> Explorer::entries() const {
  std::vector<Entry> all;
  if (list_open_) {
    for (int id : carried_) all.push_back({id, carried_name(id), ""});
  } else {
    for (const Thing& t : things_) {
      std::string there;
      if (const auto leads = leads_to_.find(t.id); leads != leads_to_.end()) {
        const auto [room, inside] = leads->second;
        if (inside) there = rooms_.get(std::to_string(room) + ".close");
        if (there.empty()) there = room_name(room);
      }
      const std::string place = t.click == Thing::Click::No ? (t.in_squares ? squares_words({ben_x_, ben_y_}, {t.middle(), t.y + t.height}, own_) : place_words(ben_x_, ben_y_, t, own_)) : t.value ? std::to_string(*t.value) : "";
      all.push_back({t.id, names_.of(t, there), place});
    }
    // "Exit to the right" says enough about its place, unless there are two.
    for (size_t i = 0; i < all.size(); i++) {
      const Thing& t = things_[i];
      if (t.is_exit && t.way && !names_.of(t.id, t.english) && std::ranges::count(all, all[i].name, &Entry::name) == 1) all[i].place.clear();
    }
  }
  std::map<std::string, int> alike, given;
  for (const Entry& e : all) alike[e.name]++;
  for (Entry& e : all)
    if (const std::string name = e.name; alike[name] > 1) e.name += " " + std::to_string(++given[name]);
  return all;
}

std::string Explorer::next(int step) {
  const auto all = entries();
  if (all.empty()) return own_.get("explore.nothing");
  const int count = static_cast<int>(all.size());
  int at = step > 0 ? 0 : count - 1;
  if (const auto now = index())
    at = static_cast<int>(*now) + step;
  else if (chosen_)  // it has gone, and the next one took its place
    at = static_cast<int>(place_) + (step > 0 ? 0 : -1);
  place_ = static_cast<size_t>(at < 0 ? count - 1 : at >= count ? 0 : at);
  choose(all[place_].id);
  chosen_name_ = all[place_].name;
  return all[place_].text();
}

std::vector<Action> Explorer::actions() const {
  if (list_open_) return {Action::Look, Action::Use};
  const auto at = index();
  if (at && things_[*at].click != Thing::Click::No) return {things_[*at].click == Thing::Click::Line ? Action::ClickLine : Action::Click};
  if (at && (things_[*at].is_exit || things_[*at].step_on)) return {Action::Walk};
  if (at && things_[*at].hands_first) return {Action::Hands, Action::Look, Action::Kick, Action::Mouth, Action::Walk};
  return {Action::Look, Action::Hands, Action::Kick, Action::Mouth, Action::Walk};
}

std::string Explorer::action_name(Action action) const { return own_.get("action." + std::to_string(static_cast<int>(action))); }
std::string Explorer::gone() const { return own_.get("explore.gone", {chosen_name_}); }

Answer Explorer::next_action(int step) {
  if (!chosen_) return {next(1)};
  if (!index()) return {gone()};
  if (using_) return {own_.get("use.with", {carried_name(*using_)})};
  if (close_up() && things_[*index()].value) {
    const Thing& t = things_[*index()];
    return {"", Order{Action::Click, step < 0 ? t.x : t.turn_down.first, step < 0 ? t.y : t.turn_down.second}};
  }
  const auto all = actions();
  action_ = (action_ + all.size() + static_cast<size_t>(step)) % all.size();
  return {action_name(all[action_])};
}

Answer Explorer::act() {
  if (!chosen_) return {next(1)};
  if (!index()) return {gone()};
  if (using_) {
    if (*using_ == *chosen_) return {own_.get("use.with", {carried_name(*using_)})};
    const Order order{Action::Use, *using_, *chosen_};
    using_.reset();
    left_by_.reset();
    return {action_name(Action::Use), order};
  }
  if (close_up() && things_[*index()].value) return {entries()[*index()].text()};  // turned with Up and Down
  const auto all = actions();
  return do_it(all[action_ % all.size()]);
}

Answer Explorer::act(Action action) {
  if (!chosen_) return {next(1)};
  if (!index()) return {gone()};
  using_.reset();
  const auto all = actions();
  if (std::ranges::find(all, action) == all.end()) return {own_.get("action.not_here", {action_name(action), action_name(all[action_ % all.size()])})};
  return do_it(action);
}

Answer Explorer::do_it(Action action) {
  if (action == Action::Use) {
    using_ = chosen_;
    list_open_ = false;
    choose({});
    return {own_.get("use.with", {carried_name(*using_)})};
  }
  left_by_.reset();
  Order order{action, *chosen_};
  if (action == Action::Click) {
    const Thing& t = things_[*index()];
    order = {action, t.x, t.y};
  }
  if (action == Action::ClickLine) order.object = *chosen_ % 1000;
  if (action == Action::Walk) {
    const Thing& t = things_[*index()];
    if (t.is_exit)
      left_by_ = t.id;
    else
      order = {Action::WalkToPoint, t.middle(), t.y + t.height};
  }
  return {action_name(action), order};
}

std::string Explorer::open_or_close() {
  if (close_up()) return {};
  if (list_open_) return cancel();
  if (carried_.empty()) return own_.get("carried.none");
  in_room_ = {chosen_, action_, place_, chosen_name_};
  list_open_ = true;
  choose({});
  const std::string first = next(1);
  return carried_.size() == 1 ? own_.get("carried.one", {first}) : own_.get("carried.count", {std::to_string(carried_.size()), first});
}

std::string Explorer::cancel() {
  if (list_open_) {
    list_open_ = false;
    choose(in_room_.id);
    action_ = in_room_.action, place_ = in_room_.place, chosen_name_ = in_room_.name;
    const auto at = index();
    return own_.get("carried.closed") + (at ? ". " + entries()[*at].text() : "");
  }
  if (!using_) return {};
  using_.reset();
  return own_.get("use.stopped");
}

std::string Explorer::arrival() const {
  std::string name = close_up() ? rooms_.get(std::to_string(room_) + ".close") : "";
  if (name.empty()) name = room_name(room_);
  const std::string more = rooms_.get(std::to_string(room_) + ".arrive");  // shown only in the picture, and needed
  return (name.empty() ? "" : name + ". ") + how_many() + (more.empty() ? "" : ". " + more);
}

std::string Explorer::how_many() const {
  if (things_.empty()) return own_.get("explore.nothing");
  return things_.size() == 1 ? own_.get("explore.one") : own_.get("explore.count", {std::to_string(things_.size())});
}

std::string Explorer::carried_name(int id) const { return names_.carried(id).value_or(own_.get("thing.unnamed")); }
std::string Explorer::room_name(int room) const { return rooms_.get(std::to_string(room) + ".name"); }

Answer Explorer::nth(size_t number) {
  if (!close_up() || number < 1 || number > things_.size()) return {};
  const auto all = entries();
  place_ = number - 1;
  choose(all[place_].id);
  chosen_name_ = all[place_].name;
  Answer answer = act();
  if (answer.order) answer.text.clear();  // its sound comes at once
  return answer;
}

std::string Explorer::news() { return std::exchange(news_, {}); }

std::string Explorer::description() const {
  const std::string at = std::to_string(room_) + ".close", name_inside = close_up() ? rooms_.get(at) : "", more = close_up() ? rooms_.get(at + ".text") : "";
  const std::string inside = more.empty() ? name_inside : name_inside + ". " + more;
  if (!inside.empty()) return inside;
  const std::string text = rooms_.get(std::to_string(room_) + ".text"), name = room_name(room_);
  if (text.empty()) return own_.get("explore.no_description");
  return name.empty() ? text : name + ". " + text;
}
