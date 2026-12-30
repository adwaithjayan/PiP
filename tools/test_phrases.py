"""Run offline pattern matching on synthetic speech variations. Requires FFmpeg with flite."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
code = """
#include "command_keys.h"
#include <cstdio>
using namespace pip;
int main() {
    CommandKeys commands;
    int failures = 0;
    for (int rep = 0; rep < 6; rep++) {
        for (int i = 0; i < 4; i++) {
            Segment seg;
            int16_t buf[Segment::Take*160]{};
            if (fread(buf, sizeof(buf), 1, stdin) != 1) return 2;
            Signature sig;
            if (!seg.Capture(buf,sig)) {printf("No speech %d %d\\n",rep,i); return 3;}
            if (rep < 3) {
                auto& key=commands.keys[i];
                if (!commands.Consistent(i,key,rep,sig)) return 4;
                key.examples[rep]=sig;
            } else {
                int actual=commands.Identify(sig);
                if (actual != (rep==5 ? -1 : i)) {
                    printf("Mismatch %d %d %d\\n",rep,i,actual);
                    ++failures;
                }
            }
        }
    }
    return failures;
}
"""
commands = ['show the clock', 'pet mode', 'weather today', 'five minute timer']
unknown = ['good morning', 'play music', 'hello there', 'time for bed']
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/'speech-test'
    subprocess.run(['c++','-std=c++17','-O2','-I',root/'firmware','-x','c++','-','-o',exe],
                   input=code.encode(), check=True)
    clips = []
    for rep, speed in enumerate([1, .95, 1.05, .92, 1.08, 1]):
        for text in unknown if rep==5 else commands:
            clips.append(subprocess.check_output(['ffmpeg','-loglevel','error','-f','lavfi',
                '-i',f'flite=text={text}:voice=slt','-af',f'atempo={speed},apad',
                '-t','2.1','-ar','16000','-ac','1','-f','s16le','-'])[:67200].ljust(67200,b'\x00'))
    subprocess.run([exe],input=b''.join(clips),check=True)
print('PASS four enrolled commands, eight speed variations and four unrelated phrases in synthetic speech')
