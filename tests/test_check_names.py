"""The name check itself: shortened names, and two things of a room that sound the same. It needs no game."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import check_names

THINGS = {(1, 10): "Floor safe", (1, 11): "Safe", (2, 12): "Safe", (2, 13): "Bunny", (2, 14): "Bunny"}


def found(spoken):
    return check_names.hard_to_tell(THINGS, lambda number, english: spoken.get(number, english))


assert found({}) == []  # the same thing twice in a room is no fault
assert found({12: "Scat. di conig."}) == ["room 2, object 12: shortened, 'Scat. di conig.'"]
assert found({10: "Coffre", 11: "Coffre", 12: "Coffre"}) == ["room 1, object 11: 'Floor safe' and 'Safe' are both 'Coffre'"]
assert found({12: "Proto 1.5"}) == []
print("OK")
