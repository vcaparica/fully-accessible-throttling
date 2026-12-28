#include "scenes/derby_watch.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <utility>

#include "game/addresses.h"

namespace {
// Each ramp's lower end, where a car goes up, and how far it reaches.
constexpr int kLeftX = 259, kLeftHighX = 383, kLeftY = 239, kRightX = 926, kRightY = 306, kRightHighY = 225;
constexpr int kUnderBen = 140, kJustLandedStun = 18;  // a car is stunned for 20 steps when another lands on it
constexpr int64_t kLookMs = 20;      // the game may be halfway through writing down a landing
constexpr int64_t kBounceMs = 2500;  // after landing on a car, Ben hops off it
constexpr int64_t kCrashAgainMs = 2000, kTurnDoneMs = 300, kStuckMs = 1000;
constexpr int kBeside = 35, kMsPerLetter = 60;

// From the middle of a car to its edge, towards a direction, as the game counts it.
int half(const CarNow& car, int direction) {
  constexpr int sizes[] = {31, 31, 29, 27, 20, 17, 15, 14, 13, 13};  // every 10 degrees, from an end to a side
  int off = std::abs(direction - car.heading) % 180;
  if (off > 90) off = 180 - off;
  return sizes[off / 10];
}

bool touching(const CarNow& a, const CarNow& b) {
  const int direction = bearing(a.x, a.y, 0, b.x, b.y).angle, across = std::abs(a.x - b.x), down = std::abs(a.y - b.y);
  constexpr int slack = 10;  // they are pushed apart at once
  return std::max(across, down) + std::min(across, down) / 2 <= half(a, -direction) + half(b, -direction) + slack;
}

// The direction on the screen, one of sixteen: exactly along a wall, a little beside it, or between two walls.
std::string direction_key(const std::string& what, int heading) {
  const int off = heading % 90;
  return std::format("{}.{}", what, heading / 90 % 4 * 4 + (off == 0 ? 0 : off <= 22 ? 1 : off < 68 ? 2 : 3));
}

int apart(const CarNow& a, const CarNow& b) { return static_cast<int>(std::lround(std::hypot(a.x - b.x, a.y - b.y))); }
const char* key_of(Car car) { return car == Car::Orange ? "orange" : car == Car::Blue ? "blue" : car == Car::Green ? "green" : "mo"; }
const char* key_of(RampPart ramp) { return ramp == RampPart::Left ? "left" : "right"; }
Bearing from(const CarNow& ben, int x, int y) { return bearing(ben.x, ben.y, ben.heading, x, y); }
}  // namespace

std::string Warnings::join(const std::string& text, bool of_the_car, int64_t now) {
  if (of_the_car || now >= until_) kept_.clear();
  const std::string all = kept_.empty() ? text : text + " " + kept_;
  if (of_the_car) kept_ = text;
  if (!kept_.empty()) until_ = now + static_cast<int64_t>(letters_in(all)) * kMsPerLetter;
  return all;
}

std::string DerbyWatch::car_name(Car car) const { return words_.get(std::string("car.") + key_of(car)); }
std::string DerbyWatch::ramp_key(const std::string& what, RampPart ramp) const { return words_.get("derby." + what + "." + key_of(ramp)); }

void DerbyWatch::reset() {
  borders_ = {};
  before_.reset(), came_down_.reset(), on_a_car_.reset(), turned_.reset();
  orange_was_on_ = RampPart::None;
  touched_.clear();
}

std::vector<DerbyNews> DerbyWatch::update(const std::optional<Derby>& derby, int64_t now, bool driving) {
  std::vector<DerbyNews> news;
  if (!derby) return away_ = true, news;
  if (std::exchange(away_, false)) free_ = now;
  if (!before_) {
    before_ = derby;
    free_ = now;
    orange_was_on_ = derby->cars.at(Car::Orange).ramp;
    direction_ = direction_key("turned", derby->cars.at(Car::Ben).heading);
    borders_.update(derby->cars.at(Car::Ben).x, derby->cars.at(Car::Ben).y);
    return news;
  }
  ben(*derby, now, news);
  orange(*derby, news);
  crashes(*derby, now, news);
  stuck(*derby, now, driving, news);
  const CarNow& ben = derby->cars.at(Car::Ben);
  if (ben.heading != before_->cars.at(Car::Ben).heading) turned_ = now;
  if (turned_ && now - *turned_ >= kTurnDoneMs) {
    turned_.reset();
    if (const auto key = direction_key("turned", ben.heading); key != std::exchange(direction_, key)) news.push_back({Priority::Event, words_.get(key), "turn"});
  }
  if (const auto key = borders_.update(ben.x, ben.y); !key.empty()) news.push_back({Priority::Event, words_.get(key), "border"});
  before_ = derby;
  return news;
}

void DerbyWatch::ben(const Derby& derby, int64_t now, std::vector<DerbyNews>& news) {
  const CarNow &ben = derby.cars.at(Car::Ben), &was = before_->cars.at(Car::Ben);
  const bool bouncing = on_a_car_ && now - *on_a_car_ < kBounceMs;
  const auto say = [&](const std::string& text) { news.push_back({Priority::Warning, text}); };
  if (ben.ramp != was.ramp && ben.ramp != RampPart::None) say(ramp_key("on_ramp", ben.ramp));
  if (was.ramp != RampPart::None && ben.ramp == RampPart::None && !ben.air) say(words_.get("derby.off_ramp"));
  if (ben.air > was.air && !was.air && !bouncing) say(words_.get(ben.air > 2 ? "derby.air" : "derby.fell"));
  if (ben.air > was.air && !was.air) jumped_ = ben.air > 2;

  if (derby.landed == Car::Ben && before_->landed != Car::Ben && !bouncing) came_down_ = now;
  if (!came_down_ || now - *came_down_ < kLookMs) return;
  came_down_.reset();
  for (Car car : {Car::Orange, Car::Blue, Car::Green, Car::Mo}) {
    const CarNow& under = derby.cars.at(car);
    if (under.stun < kJustLandedStun || apart(ben, under) > kUnderBen) continue;
    on_a_car_ = now;
    touched_[car] = now;
    const bool stalled = car == Car::Orange && derby.orange_stalled;
    news.push_back({Priority::Warning, words_.get(std::string("derby.landed.") + key_of(car)) + (stalled ? " " + words_.get("derby.it_stalled") : ""), stalled ? "car" : ""});
    return;
  }
  if (std::exchange(jumped_, false)) news.push_back({Priority::Event, words_.get("derby.down")});
}

void DerbyWatch::orange(const Derby& derby, std::vector<DerbyNews>& news) {
  const CarNow& car = derby.cars.at(Car::Orange);
  if (derby.orange_stalled != before_->orange_stalled) {
    if (!derby.orange_stalled) news.push_back({Priority::Warning, words_.get("derby.moving"), "car"});
    // Ben landing on it tells the same.
    else if (!came_down_ && derby.landed != Car::Ben) news.push_back({Priority::Warning, words_.get("derby.stalled"), "car"});
  }
  if (car.ramp != RampPart::None) {
    if (car.ramp != orange_was_on_) news.push_back({Priority::Change, ramp_key("partly", car.ramp)});
    orange_was_on_ = car.ramp;
  } else if (orange_was_on_ != RampPart::None && !car.air) {
    const bool over = orange_was_on_ == RampPart::Left ? car.x >= kLeftHighX : car.y <= kRightHighY;
    news.push_back({Priority::Change, over ? ramp_key("over", orange_was_on_) : words_.get("derby.slipped")});
    orange_was_on_ = RampPart::None;
  }
}

void DerbyWatch::stuck(const Derby& derby, int64_t now, bool driving, std::vector<DerbyNews>& news) {
  const CarNow &ben = derby.cars.at(Car::Ben), &was = before_->cars.at(Car::Ben);
  if (!driving || ben.x != was.x || ben.y != was.y) free_ = now, told_stuck_ = false;
  if (now - free_ < kStuckMs || std::exchange(told_stuck_, true)) return;
  std::string text = words_.get("derby.blocked");
  const auto beside = [&](const addr::Area& a) { return ben.x > a.left - kBeside && ben.x < a.right + kBeside && ben.y > a.top - kBeside && ben.y < a.bottom + kBeside; };
  std::optional<Car> by;
  for (const auto& [car, there] : derby.cars)
    if (car != Car::Ben && touching(ben, there)) by = car;
  if (by) text += " " + car_name(*by) + ".";
  else if (ben.ramp == RampPart::None && (beside(addr::kLeftRamp) || beside(addr::kRightRamp))) text += " " + ramp_key("ramp", beside(addr::kLeftRamp) ? RampPart::Left : RampPart::Right) + ".";
  news.push_back({Priority::Event, text, "stuck"});
}

void DerbyWatch::crashes(const Derby& derby, int64_t now, std::vector<DerbyNews>& news) {
  const CarNow &ben = derby.cars.at(Car::Ben), &was = before_->cars.at(Car::Ben);
  std::optional<Car> hit;
  for (const auto& [car, there] : derby.cars) {
    if (car == Car::Ben || !touching(ben, there)) continue;
    const auto last = touched_.find(car);
    const bool pushing = last != touched_.end() && now - last->second < kCrashAgainMs;
    const bool struck = ben.stun > was.stun || there.stun > before_->cars.at(car).stun;
    if (pushing || struck) touched_[car] = now;
    if (struck && !pushing && !came_down_ && (!hit || apart(ben, there) < apart(ben, derby.cars.at(*hit)))) hit = car;
  }
  if (hit) news.push_back({Priority::Event, words_.get(std::string("derby.crash.") + key_of(*hit)), "crash"});
}

Bearing DerbyWatch::to_orange(const Derby& derby) const {
  const CarNow& there = derby.cars.at(Car::Orange);
  return from(derby.cars.at(Car::Ben), there.x, there.y);
}

Bearing DerbyWatch::to_ramp(const Derby& derby) const {
  return followed_ == RampPart::Left ? from(derby.cars.at(Car::Ben), kLeftX, kLeftY) : from(derby.cars.at(Car::Ben), kRightX, kRightY);
}

std::string DerbyWatch::tell(int key, const Derby& derby) {
  const CarNow& ben = derby.cars.at(Car::Ben);
  const auto where = [&](const std::string& what, const Bearing& b, int reach) { return words_.get("derby.where", {what, side_words(b, reach, words_), distance_words(b, words_)}); };
  if (key == 2 || key == 3) {
    followed_ = key == 2 ? RampPart::Left : RampPart::Right;
    if (ben.ramp == followed_) return ramp_key("you_on", followed_);
    const bool climb = key == 2 ? ben.x <= kLeftX : ben.y >= kRightY, high = key == 2 ? ben.x >= kLeftHighX : ben.y <= kRightHighY;
    return where(ramp_key("ramp", followed_), to_ramp(derby), kRampReach) + " " + words_.get(climb ? "derby.side.climb" : high ? "derby.side.high" : "derby.side.beside");
  }
  const Car car = key == 1 ? Car::Orange : key == 4 ? Car::Blue : key == 5 ? Car::Mo : Car::Green;
  const CarNow& there = derby.cars.at(car);
  std::string text = where(car_name(car), from(ben, there.x, there.y), kCarReach);
  if (car == Car::Orange) text += " " + words_.get(derby.orange_stalled ? "derby.is_stalled" : "derby.is_moving");
  if (there.ramp != RampPart::None) text += " " + ramp_key("on_ramp", there.ramp);
  else if (car == Car::Orange && derby.orange_stalled) text += " " + gap(there);
  return text;
}

// From a car to the way up the ramp followed, along the screen, in half cars.
std::string DerbyWatch::gap(const CarNow& car) const {
  std::string text;
  const auto add = [&](int away, const char* more, const char* less) {
    const int halves = (std::abs(away) + kCarLength / 4) / (kCarLength / 2), whole = halves / 2;
    if (!halves) return;
    const bool half = halves % 2;
    const auto cars = !whole ? words_.get("cars.half") : whole == 1 ? words_.get(half ? "cars.one_half" : "cars.one") : words_.get(half ? "cars.many_half" : "cars.many", {std::to_string(whole)});
    text += (text.empty() ? "" : ", ") + words_.get(std::string("away.") + (away > 0 ? more : less), {cars});
  };
  const bool left = followed_ == RampPart::Left;
  add((left ? kLeftX : kRightX) - car.x, "right", "left");
  add((left ? kLeftY : kRightY) - car.y, "down", "up");
  return text.empty() ? ramp_key("there", followed_) : words_.get(std::string("derby.gap.") + key_of(followed_), {text});
}

std::string DerbyWatch::place(const Derby& derby) const {
  const CarNow& ben = derby.cars.at(Car::Ben);
  std::string text = words_.get(Borders::area(ben.x, ben.y)) + " " + words_.get(direction_key("facing", ben.heading));
  if (ben.ramp != RampPart::None) text += " " + ramp_key("on_ramp", ben.ramp);
  return text;
}
