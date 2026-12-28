import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))
from check_scenes import next_at_once, problems

said = {1: "a" * 20, 2: "b" * 20}  # 20 letters: the mod reckons 1300 ms
lines = [(1, 3000, 4200), (2, 8000, 9000)]
assert problems([(0, "x" * 50)], lines, said, 12000) == []                                # 3000 ms, ends as the line begins
assert problems([(0, "x" * 60)], lines, said, 12000) == [("over", 0, 600)]                # 600 ms into it
assert problems([(3500, "x" * 50)], lines, said, 12000) == []                             # waits to 4300, ends 7300
assert problems([(3500, "x" * 70)], lines, said, 12000) == [("over", 3500, 500)]
assert problems([(9500, "x" * 50)], lines, said, 12000) == [("end", 9500, 500)]           # the film is over first
assert problems([(0, "x" * 40), (100, "y" * 20)], lines, said, 12000) == [("over", 100, 600)]  # behind the first one
assert problems([(3100, "x" * 10)], [(1, 3000, 9000)], {1: "a" * 100}, 12000) == [("lost", 3100, 6400)]  # too late to be said
script = '''VAR_VIDEONAME[0] = "a.san"\nkernelSetFunctions.startVideo([0])\nVAR_VIDEONAME[0] = "b.san"\nkernelSetFunctions.startVideo([0])
talkActor(sound(0x1, 0xA) + "Hm.",1)\nVAR_VIDEONAME[0] = "c.san"\nkernelSetFunctions.startVideo([0])'''
assert next_at_once(script) == {"a": "b"}
assert next_at_once(script.replace('VAR_VIDEONAME[0] = "b', 'delayFrames(23)\nVAR_VIDEONAME[0] = "b')) == {}  # acted for two seconds between them
print("OK")
