"""Compile the production turn scheduler in a small x87 regression fixture.

Uses the real deadline helpers, pending-drain block and enqueue/overflow branch.
World movement is a clock-only stub; this isolates a refused deadline retry from
rendering/networking. Recorded press times are rounded to the trace's precision.
The pinned stock block is also compiled so the historical failure stays visible.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
BASE = "a59ab0cda54b8eb06fddbcd567824555812ca252"
SOURCE = "src/tron/gCycleMovement.cpp"


def function(source, signature):
    start = source.index(signature)
    cursor = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[cursor] == "{") - (source[cursor] == "}")
        cursor += 1
    return source[start:cursor]


def implementation(source, namespace):
    helpers = "\n".join(function(source, signature).replace("gCycleMovement::", "Probe::")
                        for signature in (
                            "REAL gCycleMovement::GetTurnDelay( void ) const",
                            "REAL gCycleMovement::GetTurnDelayDb( void ) const",
                            "REAL gCycleMovement::GetNextTurn( int direction ) const"))
    turn = function(source, "bool gCycleMovement::DoTurn( int dir )")
    enqueue = turn[turn.index("        int maxPendingTurns=sg_cycleTurnMemory;"):turn.rindex("    return false;")]
    enqueue = enqueue[:enqueue.rfind("    }")]
    drain = source[source.index("    // simulate exactly to the time of the next turn"):
                   source.index("    // do the rest of the timestep")]
    return "namespace " + namespace + " {\n" + r"""
using REAL=float;
float sg_delayCycle=.1f,sg_delayCycleBonus=1.f,sg_delayCycleDoublebindBonus=1.f;
float sg_delayCycleTimeBased=1.f,sg_speedCycle=30.f,sg_speedFactor=1.f;
int sg_cycleTurnMemory=3;
struct Probe {
    float lastTime=0,lastTurnTimeRight_=-10,lastTurnTimeLeft_=-10,verletSpeed_=30.f;
    std::deque<int> pendingTurns;
    std::string executed;
    int failures=0;
    bool forceReject=false;
    static float SpeedMultiplier(){return sg_speedFactor;}
    REAL GetTurnDelay()const;REAL GetTurnDelayDb()const;REAL GetNextTurn(int)const;
    __attribute__((noinline)) void TimestepCore(float time){lastTime=time;}
    __attribute__((noinline)) bool Turn(int dir){
        REAL nextTurnTime=GetNextTurn(dir);
        if(!forceReject && nextTurnTime<=lastTime){
            if(dir==1)lastTurnTimeRight_=lastTime;else lastTurnTimeLeft_=lastTime;
            executed+=dir==1?'R':'L';return true;
        }
        ++failures;
""" + enqueue + "\nreturn false;}\n" + r"""
    __attribute__((noinline)) void Step(float currentTime){
""" + drain + r"""
        if(currentTime>lastTime)TimestepCore(currentTime);
    }
};
""" + helpers + "\n}\n"


HARNESS = r"""
static void require(bool ok,const char* issue){if(!ok){std::fprintf(stderr,"FAIL: %s\n",issue);std::exit(1);}}
template<class P>std::string replay(const char* label,const float* times){
    P bike;bike.lastTime=times[0];
    const int directions[]={1,-1,-1,-1,1,-1,-1,1};int index=0;
    for(double clock=times[0];clock<times[7]+.8;clock+=.0001){
        while(index<8 && times[index]<=clock){bike.Step(times[index]);bike.Turn(directions[index++]);}
        bike.Step(float(clock));
    }
    std::printf("%s: %s (%d refused exact-time retries)\n",label,bike.executed.c_str(),bike.failures);
    return bike.executed;
}
template<class P>std::string overflow(){
    P bike;bike.lastTime=bike.lastTurnTimeRight_=bike.lastTurnTimeLeft_=0;
    for(char key:std::string("RLLLRLLR"))bike.Turn(key=='R'?1:-1);
    std::string result;for(int dir:bike.pendingTurns)result+=dir==1?'R':'L';return result;
}
int main(){
    const float first[]={.674266f,.695528f,.697288f,.743304f,.840418f,1.123361f,1.123803f,1.192520f};
    const float second[]={2.150367f,2.150367f,2.150367f,2.198555f,2.300310f,2.406813f,2.442211f,2.507292f};
    require(replay<stock::Probe>("stock first",first)=="RLLLRLLR","stock first example");
    require(replay<current::Probe>("current first",first)=="RLLLRLLR","first example changed");
    require(replay<stock::Probe>("stock queued second",second)=="RLLLLLRR","x87 fixture did not reproduce stock failure");
    require(replay<current::Probe>("current queued second",second)=="RLLLRLLR","queued second example reordered");
    require(overflow<stock::Probe>()=="RLLL" && overflow<current::Probe>()=="RLLL","normal overflow policy changed");
    for(std::deque<int> pending:{std::deque<int>{-1,1},std::deque<int>{-1,-1,-1,1,1},std::deque<int>{-1,1,1,-1,-1}}){
        current::Probe bike;bike.pendingTurns=pending;bike.forceReject=true;bike.Step(.5f);
        require(bike.pendingTurns==pending,"refused retry changed pending queue");
        require(bike.executed.empty(),"refused retry executed a turn");
    }
    current::Probe accepted;accepted.pendingTurns={-1,1};accepted.Step(.5f);
    require(accepted.executed=="L" && accepted.pendingTurns==std::deque<int>{1},"accepted retry did not remove exactly its front");
    std::puts("PASS: recorded examples preserve order; refused retries preserve FIFO; accepted retries consume one; normal overflow unchanged.");
}
"""


def run(compiler, output):
    output.mkdir(parents=True, exist_ok=True)
    stock = subprocess.check_output(["git", "show", f"{BASE}:{SOURCE}"], cwd=ROOT, text=True)
    current = (ROOT / SOURCE).read_text()
    fixture = "#include <deque>\n#include <string>\n#include <cstdio>\n#include <cstdlib>\n#include <cmath>\n"
    fixture += implementation(stock, "stock") + implementation(current, "current") + HARNESS
    source = output / "turn_precision.cpp"
    executable = output / "turn_precision.exe"
    source.write_text(fixture)
    environment = dict(os.environ, PATH=str(compiler.parent) + os.pathsep + os.environ["PATH"])
    command = [str(compiler), "-O2", "-std=gnu++14", "-mfpmath=387", "-fexcess-precision=fast",
               str(source), "-o", str(executable)]
    subprocess.run(command, env=environment, check=True)
    result = subprocess.run([str(executable)], capture_output=True, text=True)
    (output / "results.txt").write_text(result.stdout + result.stderr)
    print(result.stdout, end="")
    print(result.stderr, end="")
    result.check_returncode()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", type=Path, required=True, help="the shipped 32-bit MinGW g++.exe")
    parser.add_argument("--output", type=Path, help="keep generated fixture and result evidence here")
    arguments = parser.parse_args()
    if arguments.output:
        run(arguments.compiler.resolve(), arguments.output.resolve())
    else:
        with tempfile.TemporaryDirectory(prefix="retrocycles-turn-precision-") as directory:
            run(arguments.compiler.resolve(), Path(directory))
