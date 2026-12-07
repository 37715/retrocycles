"""Document stock queue overflow; this is a model, not a live gameplay test.

The native aaTestClassicTurnInput17 probe separately tests actual SDL dispatch.
This check proves movement outside the pending-turn drain is still stock, then
shows what its enqueue branch does when no pending turn has time to drain.
The changed drain is covered by the compiled turn_precision.py regression.
"""
from itertools import product
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[3]
BASE = "a59ab0cda54b8eb06fddbcd567824555812ca252"
SOURCE = "src/tron/gCycleMovement.cpp"
stock = subprocess.check_output(["git", "show", f"{BASE}:{SOURCE}"], cwd=ROOT).decode()
current = (ROOT / SOURCE).read_text()
def without_drain(source):
    start = source.index("    // simulate exactly to the time of the next turn")
    end = source.index("    // do the rest of the timestep", start)
    return source[:start] + source[end:]


assert without_drain(current) == without_drain(stock), "movement outside pending-turn drain differs from stock"
memory = int(re.search(r"sg_cycleTurnMemory\s*=\s*(\d+)", stock).group(1))
assert memory == 3
assert "if (size <= maxPendingTurns)" in stock
assert "if(pendingTurns.back() != dir)" in stock
assert "pendingTurns.pop_back();" in stock
assert "Turn(pendingTurns.front());" in stock
assert "pendingTurns.pop_front();" in stock


def pending(sequence):
    queue = []
    for direction in sequence:
        if len(queue) <= memory:
            queue.append(direction)
        elif queue[-1] != direction:
            queue.pop()
        else:
            queue.append(direction)
    return "".join(queue)


for count in range(1, memory + 2):
    for sequence in product("LR", repeat=count):
        assert pending(sequence) == "".join(sequence)
examples = {"LRLRL": "LRL", "LLLLR": "LLL", "RRRRL": "RRR", "RLLLRLLR": "RLLL"}
for sequence, expected in examples.items():
    assert pending(sequence) == expected
    print(f"all pending: {sequence} -> {expected}")
sequence = "RLLLRLLR"
assert sequence[:1] + pending(sequence[1:]) == "RLLL"
print("first R immediate, remainder pending: RLLLRLLR -> RLLL")
print("PASS: movement outside pending-turn drain is stock; <=4 pending turns preserve FIFO; stock enqueue overflow unchanged.")
