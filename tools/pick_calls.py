"""Find the clearest animal call in each 10 s Gemini clip, clean it and encode firmware mu-law."""
import glob, json, math, os, sys, wave
import numpy as np

SRC = sys.argv[1]; OUT = sys.argv[2]
SR_IN = 22050; SR = 11025
os.makedirs(OUT, exist_ok=True)

def load(path):
    w = wave.open(path); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float32) / 32768
    return x

def stft(x, n=1024, h=256):
    win = np.hanning(n).astype(np.float32)
    pad = np.concatenate([np.zeros(n), x, np.zeros(n)])
    frames = [pad[i:i+n]*win for i in range(0, len(pad)-n, h)]
    return np.fft.rfft(np.array(frames), axis=1), win, n, h, len(x)

def istft(S, win, n, h, length):
    frames = np.fft.irfft(S, n=n, axis=1)
    out = np.zeros(h*len(frames)+n); norm = np.zeros_like(out)
    for i, f in enumerate(frames):
        out[i*h:i*h+n] += f*win; norm[i*h:i*h+n] += win*win
    out /= np.maximum(norm, 1e-6)
    return out[n:n+length]

def denoise(x):
    S, win, n, h, L = stft(x)
    mag = np.abs(S)
    frame_e = (mag**2).sum(1)
    quiet = frame_e <= np.percentile(frame_e, 15)
    noise = np.median(mag[quiet], axis=0) if quiet.sum() > 4 else np.percentile(mag, 10, axis=0)
    gain = np.clip(1 - 2.0*noise/np.maximum(mag, 1e-9), 0.06, 1.0)
    # smooth the gain over time to avoid musical noise
    k = np.ones(5)/5
    gain = np.apply_along_axis(lambda g: np.convolve(g, k, 'same'), 0, gain)
    return istft(S*gain, win, n, h, L)

def biquad(x, b, a):
    y = np.zeros_like(x); x1=x2=y1=y2=0.0
    for i, v in enumerate(x):
        o = b[0]*v + b[1]*x1 + b[2]*x2 - a[1]*y1 - a[2]*y2
        x2, x1, y2, y1 = x1, v, y1, o; y[i] = o
    return y

def hp(x, f, sr):
    w = 2*math.pi*f/sr; c = math.cos(w); al = math.sin(w)/(2*0.707)
    b = [(1+c)/2, -(1+c), (1+c)/2]; a0 = 1+al
    return biquad(x, [v/a0 for v in b], [1, -2*c/a0, (1-al)/a0])

def lp(x, f, sr):
    w = 2*math.pi*f/sr; c = math.cos(w); al = math.sin(w)/(2*0.707)
    b = [(1-c)/2, 1-c, (1-c)/2]; a0 = 1+al
    return biquad(x, [v/a0 for v in b], [1, -2*c/a0, (1-al)/a0])

def events(x, sr):
    hop = int(sr*0.01); n = len(x)//hop
    e = np.array([np.sqrt(np.mean(x[i*hop:(i+1)*hop]**2)+1e-12) for i in range(n)])
    db = 20*np.log10(e)
    floor = np.percentile(db, 20); peak = db.max()
    thr = max(floor + 12, peak - 26)
    on = db > thr
    # close gaps under 120 ms
    ev = []; i = 0
    while i < n:
        if on[i]:
            j = i
            while j < n and (on[j] or (j+12 < n and on[j:j+12].any())):
                j += 1
            ev.append((i, j)); i = j
        else:
            i += 1
    merged = list(ev)
    for k in range(len(ev)-1):
        a, b = ev[k]; c, d = ev[k+1]
        if (b-a) < 45 and (d-c) < 45 and c-b < 40 and d-a <= 120:
            merged.append((a, d))
    out = []
    for a, b in merged:
        dur = (b-a)*0.01
        if dur < 0.12: continue
        loud = db[a:b].mean()
        snr = loud - floor
        # prefer 0.4..1.3 s calls that are loud and clear of the floor
        fit = (1.15 if dur >= 0.45 else 1.0) if 0.35 <= dur <= 1.4 else (0.6 if dur < 0.35 else max(0.3, 1.4/dur))
        out.append(dict(start=a*0.01, end=b*0.01, dur=dur, loud=float(loud-peak), snr=float(snr),
                        score=float((snr + 0.5*(loud-peak)) * fit)))
    return sorted(out, key=lambda d: -d['score']), float(floor), float(peak)

def mulaw(y):
    y = np.clip(y, -1, 1)
    c = np.sign(y)*np.log1p(255*np.abs(y))/math.log(256)
    q = np.round(c*127).astype(np.int8)
    return q

def decode(q):
    y = q.astype(np.float32)/127
    return np.sign(y)*(256**np.abs(y)-1)/255

MAXLEN = 1.3
report = {}
for path in sorted(glob.glob(os.path.join(SRC, '*.wav'))):
    name = os.path.basename(path)[:-4]
    x = load(path)
    x = hp(x, 70, SR_IN)
    clean = denoise(x)
    evs, floor, peak = events(clean, SR_IN)
    cands = []
    for k, ev in enumerate(evs[:3]):
        s = max(0, ev['start'] - 0.015); e = min(len(clean)/SR_IN, s + min(MAXLEN, ev['dur'] + 0.12))
        seg = clean[int(s*SR_IN):int(e*SR_IN)].copy()
        seg = lp(seg, 4800, SR_IN)
        seg = seg[::2]  # 22050 -> 11025 after low-pass
        fi = int(SR*0.004); seg[:fi] *= np.linspace(0, 1, fi)
        fo = min(len(seg)//3, int(SR*0.12)); seg[-fo:] *= np.linspace(1, 0, fo)**1.5
        seg = seg / (np.abs(seg).max()+1e-9) * 0.95
        q = mulaw(seg)
        cid = f'{name}_c{k+1}'
        q.tofile(os.path.join(OUT, cid + '.mulaw'))
        dec = decode(q)
        with wave.open(os.path.join(OUT, cid + '.wav'), 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
            w.writeframes((dec*32767).astype(np.int16).tobytes())
        cands.append(dict(id=cid, at=round(s, 2), dur=round(len(q)/SR, 2), bytes=len(q), score=round(ev['score'], 1), snr=round(ev['snr'], 1)))
    report[name] = dict(floor=round(floor, 1), events=len(evs), cands=cands)
    print(name, len(evs), [(c['at'], c['dur'], c['score']) for c in cands])
json.dump(report, open(os.path.join(OUT, 'report.json'), 'w'), indent=1)
