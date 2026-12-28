"""Makes assets/sound/standard/Check: a wooden knock and two short bell notes that go up.

Usage: check_sound.py check.wav, then turn it into .ogg and .mp3 with ffmpeg."""
import math, random, struct, sys, wave
RATE=44100; N=int(RATE*.42); random.seed(1); x=[0.0]*N
low=0.0
for i in range(N):
    t=i/RATE
    low+=0.25*(random.uniform(-1,1)-low)
    x[i]+=1.3*low*math.exp(-t/.006)+.55*math.sin(2*math.pi*210*t)*math.exp(-t/.022)
for start,f in ((.0,880.0),(.085,1318.5)):
    for i in range(int(start*RATE),N):
        t=i/RATE-start
        a=min(1,t/.002)
        x[i]+=a*(.42*math.sin(2*math.pi*f*t)*math.exp(-t/.085)+.14*math.sin(2*math.pi*2.76*f*t)*math.exp(-t/.03)+.10*math.sin(2*math.pi*2*f*t)*math.exp(-t/.05))
fade=int(.02*RATE)
for i in range(fade): x[N-1-i]*=i/fade
p=max(map(abs,x))
with wave.open(sys.argv[1],'wb') as w:
    w.setnchannels(1);w.setsampwidth(2);w.setframerate(RATE)
    w.writeframes(b''.join(struct.pack('<h',int(30000*v/p)) for v in x))
