#include "kayak020/Engine.h"

namespace kayak020
{
namespace
{
    constexpr float kPi = 3.14159265f, kRad = 0.159154943f;               // kRad: radians to cycles
    constexpr float kMiddle = 48.0f;                                      // the note free-running sections are tuned to
    constexpr float kOutGain = 0.5f;                                      // headroom, before Volume

    inline float noteHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }
    // tan (pi x) for a filter setting (x = cutoff / rate, up to 0.44), accurate to 0.2%
    inline float prewarp (float x)
    {
        const float w = kPi * std::min (x, 0.44f), w2 = w * w;
        return w * (945.0f - 105.0f * w2 + w2 * w2) / (945.0f - 420.0f * w2 + 15.0f * w2 * w2);
    }
}

// ------------------------------------------------------------------------------------------------ control mappings

float attackSeconds (float k)  { return 0.001f * std::pow (10000.0f, clampf (k, 0.0f, 1.0f)); }
float releaseSeconds (float k) { return 0.005f * std::pow (4000.0f, clampf (k, 0.0f, 1.0f)); }
float glideSeconds (float k)   { return k <= 0.0f ? 0.0f : 0.002f * std::pow (2500.0f, clampf (k, 0.0f, 1.0f)); }

float harmonicRatio (float knob)
{
    const float x = (std::fabs (knob) - 0.02f) / 0.98f;
    if (x <= 0.0f) return 1.0f;
    if (knob > 0.0f) return std::exp2 (4.0f * std::min (1.0f, x));
    if (x <= 0.8f) return std::exp2 (-3.0f * x / 0.8f);
    return 0.125f * std::max (0.0f, 1.0f - (x - 0.8f) / 0.2f);
}

float detuneCents (float knob) { return 100.0f * amountCurve (knob); }
float biasHz (float knob)      { return 5.0f * amountCurve (knob); }

float stretchOf (float knob)
{
    const float half = 2.0f * clampf (knob, 1.0f, 6.0f), n = std::floor (half + 0.5f), d = 2.0f * (half - n);
    return 0.5f * (n + (d < 0.0f ? -0.5f : 0.5f) * std::pow (std::fabs (d), 2.2f));
}

void orderBlend (float order, int& first, float& second)
{
    const float x = clampf (order, 0.0f, 1.0f) * (float) (kNumOrders - 1);
    first = std::min ((int) x, kNumOrders - 2);
    second = smooth01 ((x - (float) first - 0.2f) / 0.6f);               // each position has room around it
}

// ------------------------------------------------------------------------------------------------ set-up

Engine::Engine()
{
    scales::get (scales::Tet, 0);                                        // builds the tables before the audio thread
    prepare (48000.0, 512);
}

void Engine::prepare (double sampleRate, int)
{
    sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    for (int i = 0; i < 3; ++i)
        for (auto& d : decim[i]) d.prepare (sr, factorFor (i));
    auto coef = [this] (double seconds) { return (float) (1.0 - std::exp (-1.0 / (seconds * sr))); };
    cCtl = coef (0.005);
    cPitch = coef (0.003);
    cAmpUp = coef (0.0015);
    cSlot = coef (0.0008);
    limRelease = coef (0.12);
    dcR = 1.0 - 2.0 * (double) kPi * 5.0 / sr;
    qStep = (float) (1.0 / (0.006 * sr));
    setFactor (factorFor (params.quality));
    reset();
}

void Engine::setFactor (int f)
{
    factor = f;
    decimIdx = f == 2 ? 0 : (f == 8 ? 2 : 1);
    osStep = (float) (1.0 / (sr * f));
    jumpDecay = (float) std::exp (-1.0 / (0.001 * sr * f));
    joinDecay = (float) std::exp (-1.0 / (0.0015 * sr * f));
}

void Engine::reset()
{
    stackSize = 0;
    gate = false;
    buttonWas = params.trigger;
    amp = 0.0f;
    bendTarget = 0.0f;
    glideLeft = 0.0f;
    playedYet = false;
    lastNote = 48;
    pitch = 48.0;
    velTarget = 1.0f;
    newStepWas = params.newStep; newAllWas = params.newAll; undoWas = params.undo;
    live = false;
    drift = 0.0;
    ds.restart();
    dsNow = ds.target;
    sinceStart = 1 << 30;
    quietStart = false;
    ufg.restart (params.ufgMode == UfgLoop);
    walkPos = walkNow = 0.0f; walkClock = 0.0; rng = 0x2545F491u;
    snapControls();
    updateUfgSpeed (1.0f);
    restartSound();
    for (auto& pair : decim) for (auto& d : pair) d.reset();
    for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = 0.0;
    showPattern();
    limiter = 1.0f;
    joinL = joinR = rawL = rawR = 0.0f;
    joinNext = false;
    qGain = 1.0f;
    qHold = 0;
}

void Engine::setParams (const Params& p)
{
    params = p;
    stretchTo = stretchOf (p.stretch);
}

// Both oscillators, their filters and the folder's slow turn at their starting point.
void Engine::restartSound()
{
    ph = psi = bias = 0.0;
    pullPh = pullPsi = 0.0;
    dsMean = 0.5f;
    crossNow = 0.0;
    mod.reset();
    fFb = fMod = fCross = {};
    lastSine = 0.0f;
    ufgMean = 0.4f;
    modulo = ufg.value;
}

void Engine::startPlayback()
{
    ds.restart();
    dsNow = ds.target;
    drift = 0.0;
    sinceStart = 1 << 30;
    quietStart = false;
    ufg.restart (params.ufgMode == UfgLoop);
    walkPos = walkNow = 0.0f; walkClock = 0.0; rng = 0x2545F491u;
    snapControls();
    updateUfgSpeed (1.0f);
    restartSound();
    joinNext = true;
}

// ------------------------------------------------------------------------------------------------ the pattern

void Engine::loadPattern (const Pattern& p)
{
    ds.load (p);
    dsNow = ds.target;
    newStepWas = params.newStep; newAllWas = params.newAll; undoWas = params.undo;
    showPattern();
}

void Engine::showPattern()
{
    for (int i = 0; i < Pattern::kSteps; ++i) viewStep[i].store (DeltaSigma::value (ds.tape.step[i]), std::memory_order_relaxed);
    viewStart.store (ds.tape.start, std::memory_order_relaxed);
    viewCount.store (kLengths[ds.tape.length], std::memory_order_relaxed);
    viewNow.store (ds.pos, std::memory_order_relaxed);
    viewValue.store (ds.target, std::memory_order_relaxed);
}

Engine::PatternView Engine::patternView() const
{
    PatternView v;
    for (int i = 0; i < Pattern::kSteps; ++i) v.step[i] = viewStep[i].load (std::memory_order_relaxed);
    v.start = viewStart.load (std::memory_order_relaxed);
    v.count = viewCount.load (std::memory_order_relaxed);
    v.now = viewNow.load (std::memory_order_relaxed);
    v.value = viewValue.load (std::memory_order_relaxed);
    return v;
}

// Length and Undo, once per project sample. Undo held down goes on stepping back.
void Engine::patternControls()
{
    if (ds.setLength (params.length)) windowMoved = true;
    if (params.undo)
    {
        if (! undoWas) { ds.undo(); undoHeld = 0; stepsEdited = true; }
        else if (++undoHeld >= (int) (0.5 * sr))
        {
            ds.undo();
            stepsEdited = true;
            undoHeld -= (int) (0.12 * sr);
        }
    }
    undoWas = params.undo;
}

// A UFG that is tuned by its own knob is never exactly in step with the Mod on the module. Here both can land on the same
// numbers (first load with any C: 64 : 1), and every clock would read the same value. So a free UFG reads the Mod a
// twentieth of a cycle later at every clock, the beat of fig. 9.3. With the UFG on Root, or the Mod following the UFG,
// ratios are meant to be exact and stay so (fig. 9.4).
double Engine::patternDrift() const
{
    const bool free = (params.rootSend == SendOsc || params.rootSend == SendNone) && params.follows != FollowUfg;
    return free ? 0.05 * (double) (1.0f - dsFast) : 0.0;
}

// How Smooth and the corners of the steps behave at this clock speed.
void Engine::patternFilters (float clockHz)
{
    dsFast = clampf (std::log2 (std::max (1.0f, clockHz) * 0.05f), 0.0f, 1.0f);
    if (dsFast > 0.0f) dsSmoothG = prewarp (std::min (clockHz * std::exp2 (5.0f - 8.0f * params.smooth), 16000.0f) * osStep);
    dsEdgeG = std::min (0.5f, 6.2832f * clampf (4.0f * clockHz, 300.0f, 12000.0f) * osStep);
}

// One oversampled step of the UFG and of the pattern that it clocks.
float Engine::tickUfg (double inc, bool loop, bool held)
{
    skewNow = sSkewD.v == 0.0f ? sSkew.v : clampf (sSkew.v + sSkewD.v * dsNow, 0.0f, 1.0f);
    const float u = ufg.tick (inc, skewNow, sForm.v, loop, params.ufgType, held, jumpDecay);
    bool clocked = false;
    if (ufg.began != Ufg::None)
    {
        // Q-Trig restarts the UFG without moving the pattern on (a pattern on the pitch would chase itself); keys that
        // arrive together count once.
        const bool natural = ufg.began == Ufg::Natural;
        clocked = natural || (! quietStart && sinceStart > (int) (0.005 * sr));
        quietStart = false;
        if (clocked)
        {
            if (live) drift += patternDrift();
            const double s = live ? 0.5 + 0.5 * mod.sampleAt ((1.0 - ufg.ago) * modInc + drift, crossNow) : -1.0;
            ds.clock (s < 0.0 && live ? 0.0 : std::min (1.0, s), params.chance, params.smooth, natural);
        }
        sinceStart = 0;
    }
    dsNow = ds.tick ((float) inc, clocked, (float) ufg.ago, params.smooth, dsFast, dsSmoothG, dsEdgeG);
    return u;
}

// ------------------------------------------------------------------------------------------------ notes

void Engine::moveTo (int note)
{
    const float seconds = glideSeconds (params.glide);
    if (! playedYet || seconds <= 0.0f) { pitch = note; glideLeft = 0.0f; }
    else glideLeft = seconds;
    lastNote = note;
    playedYet = true;
}

void Engine::noteOn (int note, float velocity)
{
    note = std::min (127, std::max (0, note));
    if (velocity <= 0.0f) { noteOff (note); return; }
    for (int i = 0; i < stackSize; ++i)
        if (stack[i] == note) { for (int k = i; k + 1 < stackSize; ++k) stack[k] = stack[k + 1]; --stackSize; break; }
    if (stackSize < 128) stack[stackSize++] = note;
    const bool fromSilence = ! params.drone && amp <= 0.0f;
    moveTo (note);
    velTarget = clampf (velocity, 0.0f, 1.0f);
    gate = true;
    if (params.keysTrig)
    {
        const float sk = clampf (sSkewD.v == 0.0f ? params.skew : skewNow, 0.002f, 0.998f);
        ufg.trigger (params.ufgType, sk);
        if (fromSilence) ufg.jump = 0.0f; else ufg.absorb (sk, params.ufgShape);
        if (fromSilence) ufg.value = 0.0f;
    }
    if (fromSilence)                                                     // every first note starts the same way
    {
        snapControls();
        restartSound();
        joinL = joinR = 0.0f;
    }
}

void Engine::noteOff (int note)
{
    for (int i = 0; i < stackSize; ++i)
        if (stack[i] == note)
        {
            const bool top = i == stackSize - 1;
            for (int k = i; k + 1 < stackSize; ++k) stack[k] = stack[k + 1];
            --stackSize;
            if (stackSize == 0) gate = false;
            else if (top) moveTo (stack[stackSize - 1]);                 // back to the note still held
            return;
        }
}

void Engine::allNotesOff()
{
    stackSize = 0;
    gate = false;
}

// ------------------------------------------------------------------------------------------------ controls

Engine::Route Engine::route (float morph, float d)
{
    // The three positions of this version. My version's numbers; the roles are the manual's (table 6.1).
    const Route fbpm { 1.12f * d, 5.0f * d, 0.0f, 0.0f, 0.0f, 0.0f };
    const Route twoop { 0.0f, 0.0f, 6.0f * d * d + 0.8f * d, 5.0f * d, 0.0f, 0.0f };
    const Route xpm { 0.0f, 0.0f, 4.0f * d * d + 0.8f * d, 5.0f * d, 3.0f * d * d + 0.4f * d, 5.0f * d - 1.0f };
    auto mix = [] (const Route& a, const Route& b, float t)
    {
        return Route { lerp (a.fb, b.fb, t), lerp (a.fbCut, b.fbCut, t), lerp (a.mpm, b.mpm, t),
                       lerp (a.mCut, b.mCut, t), lerp (a.xpm, b.xpm, t), lerp (a.xCut, b.xCut, t) };
    };
    return morph >= (float) TWOOP ? mix (twoop, fbpm, morph - (float) TWOOP) : mix (xpm, twoop, morph - (float) XPM);
}

namespace
{
    // The nearest part of the ring that works in this version (positions beyond it play as its nearest end).
    float usableMorph (float m)
    {
        if (m >= kMorphLo) return std::min (m, kMorphHi);
        return m < 2.0f ? kMorphHi : kMorphLo;
    }
    float ufgAmount (float amount, int source) { return source == SrcUfg ? amountCurve (amount) : 0.0f; }
    float dsAmount (float amount, int source)  { return source == SrcDeltaSigma ? amountCurve (amount) : 0.0f; }
    float rootSteps (float st, int steps)
    {
        return steps == StepsSemitones ? std::round (st) : (steps == StepsOctaves ? 12.0f * std::round (st / 12.0f) : st);
    }
    float volumeGain (float db) { return db <= -59.95f ? 0.0f : std::pow (10.0f, db / 20.0f); }
    float velGain (float vel, float amount) { return 1.0f - amount + amount * vel * std::sqrt (vel); }
}

void Engine::snapControls()
{
    const Params& p = params;
    sMorph.v = usableMorph (p.morph);
    sShift.v = p.shift; sDepth.v = p.depth; sShape.v = p.shape;
    sMorphA.v = ufgAmount (p.morphAmt, p.morphSrc); sShiftA.v = ufgAmount (p.shiftAmt, p.shiftSrc);
    sDepthA.v = ufgAmount (p.depthAmt, p.depthSrc); sShapeA.v = ufgAmount (p.shapeAmt, p.shapeSrc);
    sMorphD.v = dsAmount (p.morphAmt, p.morphSrc); sShiftD.v = dsAmount (p.shiftAmt, p.shiftSrc);
    sDepthD.v = dsAmount (p.depthAmt, p.depthSrc); sShapeD.v = dsAmount (p.shapeAmt, p.shapeSrc);
    sFmD.v = dsAmount (p.pitchAmt, p.pitchSrc); sModD.v = dsAmount (p.modAmt, p.modSrc);
    sSkewD.v = amountCurve (p.skewMod);
    sStretch.v = stretchTo; sDamp.v = p.damped;
    sBias.v = biasHz (p.detune);
    sVel.v = velGain (velTarget, p.velocity);
    sBend.v = bendTarget;
    sRoot.v = rootSteps (p.root, p.rootSteps) + p.rootFine;
    sFm.v = ufgAmount (p.pitchAmt, p.pitchSrc);
    sHarm.v = p.harmonic; sModA.v = ufgAmount (p.modAmt, p.modSrc); sTune.v = detuneCents (p.detune);
    sSkew.v = p.skew; sForm.v = p.ufgShape;
    sOscL.v = p.oscLevel; sModL.v = p.modLevel; sUfgL.v = p.ufgLevel;
    sVol.v = volumeGain (p.volume);
    sOsc.v = 1.0e9f;                                                     // (these two are taken as they are at the next sample)
    modSnap = true;
    qReady = false;
}

// Where the pitch is now: the played note (gliding), pitch bend, Root.
void Engine::movePitch()
{
    if (glideLeft > 0.0f)
    {
        const float dt = (float) (1.0 / sr);
        if (glideLeft <= dt) { pitch = lastNote; glideLeft = 0.0f; }
        else { pitch += ((double) lastNote - pitch) * (double) (dt / glideLeft); glideLeft -= dt; }
    }
    else pitch = lastNote;
    sBend.next (bendTarget, cPitch);
    sRoot.next (rootSteps (params.root, params.rootSteps) + params.rootFine, cPitch);
}

// The UFG's speed, Walk included. sUfg holds it in octaves above 1 Hz.
void Engine::updateUfgSpeed (float coef)
{
    const Params& p = params;
    // Walk: a slow random wander between -1 and +1, a new small step every millisecond, gently smoothed.
    walkClock += 1000.0 / sr;
    while (walkClock >= 1.0)
    {
        walkClock -= 1.0;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float r = (float) (rng >> 8) * (2.0f / 16777216.0f) - 1.0f;
        walkPos = clampf (walkPos * 0.9996f + 0.045f * r, -1.0f, 1.0f);
        walkNow += 0.01f * (walkPos - walkNow);
    }
    const bool followsRoot = p.rootSend == SendUfg || p.rootSend == SendBoth;
    const float base = followsRoot ? (float) pitch + sBend.v + sRoot.v : kMiddle;
    float st = 12.0f * p.time;
    if (followsRoot && p.scaleSystem != 0) st = scales::quantise (p.scaleSystem, p.scale, st);
    float oct = (base + st - 69.0f) / 12.0f + 8.78135971f;                // log2 (440)
    // Walk is worth up to two octaves each way, less and less as the UFG reaches audio speed.
    if (p.walk != 0.0f) oct += 2.0f * amountCurve (p.walk) * walkNow / (1.0f + std::exp2 (oct) * (1.0f / 40.0f));
    sUfg.next (clampf (oct, -8.0f, 13.6f), coef);
    sSkew.next (p.skew, cCtl);
    sForm.next (p.ufgShape, cCtl);
    sSkewD.next (amountCurve (p.skewMod), cCtl);
    if (sinceStart < (1 << 30)) ++sinceStart;

    const bool pressed = p.trigger && ! buttonWas;
    buttonWas = p.trigger;
    if (pressed)
    {
        const float sk = clampf (sSkewD.v == 0.0f ? sSkew.v : skewNow, 0.002f, 0.998f);
        ufg.trigger (p.ufgType, sk);
        ufg.absorb (sk, sForm.v);
    }
}

// No note, no drone, nobody looking: only the UFG goes on, so its rhythm does not stop between notes.
void Engine::tickIdle()
{
    movePitch();
    updateUfgSpeed (cPitch);
    patternControls();
    newStepWas = params.newStep; newAllWas = params.newAll;               // (a press is dealt with in renderSample)
    const double inc = std::exp2 ((double) sUfg.v) * (double) osStep;
    const bool held = gate || params.trigger;
    patternFilters (std::exp2 (sUfg.v));
    for (int k = 0; k < factor; ++k) tickUfg (inc, params.ufgMode == UfgLoop, held);
}

// ------------------------------------------------------------------------------------------------ one project sample

void Engine::renderSample (float& left, float& right)
{
    const Params& p = params;

    // ---- pitch
    movePitch();
    updateUfgSpeed (cPitch);
    patternControls();
    const float ufgHzNow = std::exp2 (sUfg.v);
    patternFilters (ufgHzNow);

    const float root = (float) pitch + sBend.v + sRoot.v;
    const bool oscRoot = p.rootSend == SendOsc || p.rootSend == SendBoth;
    // A slow UFG moves pitch in octaves; between 20 and 40 Hz that hands over to through-zero FM (manual p. 40).
    const float asFm = clampf (std::log2 (std::max (1.0f, ufgHzNow) * 0.05f), 0.0f, 1.0f);
    const float pitchA = sFm.next (ufgAmount (p.pitchAmt, p.pitchSrc), cCtl);
    const float pitchD = sFmD.next (dsAmount (p.pitchAmt, p.pitchSrc), cCtl);
    float offset = p.freq + 60.0f * pitchA * (1.0f - asFm) * modulo + 60.0f * pitchD * (1.0f - asFm) * ds.stepped();
    if (oscRoot && p.scaleSystem != 0)
    {
        if (offset != qIn || p.scaleSystem != qSys || p.scale != qScale)
        {
            const float was = qOut;
            qIn = offset; qSys = p.scaleSystem; qScale = p.scale;
            qOut = scales::quantise (qSys, qScale, offset);
            // Q-Trig: every new note of the scale starts the UFG again (not if it has only just begun)
            if (p.qTrig && qReady && live && qOut != was && sinceStart > (int) (0.005 * sr))
            {
                const float sk = clampf (skewNow, 0.002f, 0.998f);
                ufg.trigger (p.ufgType, sk);
                ufg.absorb (sk, sForm.v);
                quietStart = ufg.pending != Ufg::None;
                sinceStart = 0;
            }
        }
        offset = qOut;
        qReady = true;
    }
    if (sOsc.v > 1.0e8f) sOsc.v = offset;
    sOsc.next (offset, cPitch);
    const float oscNote = (oscRoot ? root : kMiddle) + sOsc.v;
    const float osc = clampf (noteHz (oscNote), 0.01f, 18000.0f);

    // ---- the Mod's pitch and partials
    const float followed = p.follows == FollowRoot ? noteHz (root) : (p.follows == FollowUfg ? ufgHzNow : osc);
    const float modA = sModA.next (ufgAmount (p.modAmt, p.modSrc), cCtl);
    sHarm.next (p.harmonic, cCtl);
    float ratio = harmonicRatio (sHarm.v);
    if (modA != 0.0f) ratio *= std::exp2 (5.0f * modA * (1.0f - asFm) * modulo);
    const float modD = sModD.next (dsAmount (p.modAmt, p.modSrc), cCtl);
    if (modD != 0.0f) ratio *= std::exp2 (5.0f * modD * (1.0f - asFm) * ds.stepped());
    float quant = ratio;
    int o1; float second;
    orderBlend (p.order, o1, second);
    if (o1 == OrdQuantised - 1 && second > 0.0f)
    {
        if (p.scaleSystem != 0) { if (ratio >= 0.125f) quant = std::exp2 (scales::quantise (p.scaleSystem, p.scale, 12.0f * std::log2 (ratio)) / 12.0f); }
        else if (ratio >= 1.0f) quant = std::round (ratio);
        else if (ratio >= 0.12f) quant = 1.0f / std::round (1.0f / ratio);
    }
    if (modSnap) { mod.snap (ratio, quant, o1, o1 + 1, second); modSnap = false; }
    else mod.aim (ratio, quant, o1, o1 + 1, second, cSlot);
    const float modBase = clampf (followed * std::exp2 (sTune.next (detuneCents (p.detune), cPitch) / 1200.0f), 0.0f, 18000.0f);
    const float modMean = std::max (0.01f, modBase * mod.meanRatio);      // where the Mod's energy is
    float fades[4];
    for (int i = 0; i < 4; ++i)
        fades[i] = clampf ((20000.0f - modBase * mod.ratioOf (mod.slot[i])) * (1.0f / 3000.0f), 0.0f, 1.0f);

    // ---- New Step and New All: running totals of the Mod, from an arbitrary point of its cycle
    modInc = (double) (modBase * osStep);
    if ((p.newStep && ! newStepWas) || (p.newAll && ! newAllWas))
    {
        ModOsc copy = mod;
        if (! live) copy.reset();                                        // (at rest its phase depends on the panel being open)
        const double from = 720.0 * (double) ds.chanceDraw(), beat = patternDrift() * (0.6 + 2.0 * (double) ds.chanceDraw());
        const double perClock = modInc / std::max (1.0e-9, (double) ufgHzNow * (double) osStep) + beat;
        auto next = [&] (int k) { return clampf ((float) (0.5 + 0.5 * copy.sampleAt (from + perClock * (double) k, 0.0)), 0.0f, 1.0f); };
        if (p.newAll && ! newAllWas) ds.newAll (next);
        else ds.newStep (next (0));
        stepsEdited = true;
    }
    newStepWas = p.newStep; newAllWas = p.newAll;

    // ---- smoothed controls
    const float dMorph = sMorphD.next (dsAmount (p.morphAmt, p.morphSrc), cCtl), dShift = sShiftD.next (dsAmount (p.shiftAmt, p.shiftSrc), cCtl);
    const float dDepth = sDepthD.next (dsAmount (p.depthAmt, p.depthSrc), cCtl), dShape = sShapeD.next (dsAmount (p.shapeAmt, p.shapeSrc), cCtl);
    const float damp = sDamp.next (p.damped, cCtl);
    const float mMorph = sMorph.next (usableMorph (p.morph), cCtl), aMorph = sMorphA.next (ufgAmount (p.morphAmt, p.morphSrc), cCtl);
    const float mShift = sShift.next (p.shift, cCtl), aShift = sShiftA.next (ufgAmount (p.shiftAmt, p.shiftSrc), cCtl);
    const float mDepth = sDepth.next (p.depth, cCtl), aDepth = sDepthA.next (ufgAmount (p.depthAmt, p.depthSrc), cCtl);
    const float mShape = sShape.next (p.shape, cCtl), aShape = sShapeA.next (ufgAmount (p.shapeAmt, p.shapeSrc), cCtl);
    const float biasInc = sBias.next (biasHz (p.detune), cCtl) * osStep;
    const float lOsc = sOscL.next (p.oscLevel, cCtl), lMod = sModL.next (p.modLevel, cCtl), lUfg = sUfgL.next (p.ufgLevel, cCtl);
    const float vol = sVol.next (volumeGain (p.volume), cCtl) * sVel.next (velGain (velTarget, p.velocity), cAmpUp);

    // ---- amp: a straight attack, an exponential release (its time is the fall of 60 dB)
    if (p.drone || gate) amp = std::min (1.0f, amp + 1.0f / std::max (1.0f, attackSeconds (p.attack) * (float) sr));
    else { amp *= std::exp (-6.9f / (releaseSeconds (p.release) * (float) sr)); if (amp < 1.0e-5f) amp = 0.0f; }

    const double ufgInc = (double) ufgHzNow * (double) osStep;
    const bool loop = p.ufgMode == UfgLoop, held = gate || p.trigger;
    const float inc = osc * osStep, stretch = sStretch.next (stretchTo, cPitch);
    const float fmDeep = 8.0f * pitchA * asFm, modFm = 8.0f * modA * asFm;
    const float fmDeepD = 8.0f * pitchD * asFm, modFmD = 8.0f * modD * asFm;
    const float topShift = std::min (25.0f, std::max (0.0f, (16000.0f / osc - 1.0f) / stretch));
    const float topFold = std::max (0.0f, 14000.0f / osc / stretch - 3.0f);
    const float meanCoef = std::min (1.0f, 60.0f * osStep);
    // Damped sync: a correction of phase is let out over up to half a UFG cycle, shrinking to an instant at full.
    float pullRate = 0.0f;
    if (damp > 0.0f || pullPh != 0.0 || pullPsi != 0.0)
    {
        const float slack = (1.0f - damp) * (1.0f - damp) * (1.0f - damp);
        const float least = pullSoft ? 0.001f / osStep : 0.375f * (float) factor;       // (softer when a key cuts into a cycle)
        pullRate = 1.0f - std::exp (-1.0f / (least + slack * 0.5f / std::max (1.0e-9f, (float) ufgInc)));
    }
    // At a whole or half Stretch the harmonics are drawn into line with the fundamental.
    if (const int twice = (int) std::lround (2.0f * stretch); std::fabs (2.0f * stretch - (float) twice) < 1.0e-4f)
    {
        const double parts = (twice & 1) ? 2.0 : 1.0, off = parts * (psi - 0.5 * (double) twice * ph), err = off - std::floor (off + 0.5);
        if (std::fabs (err) > 1.0e-7) psi = wrap1 (psi - err / parts * (double) cCtl);
    }

    float bufL[kMaxFactor], bufR[kMaxFactor];
    float yS = 0.0f, yC = 0.0f, m = 0.0f;
    for (int k = 0; k < factor; ++k)
    {
        // ---- the UFG and what it moves
        const float u = tickUfg (ufgInc, loop, held), w = dsNow;
        ufgMean += meanCoef * (u - ufgMean);
        dsMean += meanCoef * (w - dsMean);
        const float s = clampf (mShift + aShift * u + dShift * w, 0.0f, 1.0f);
        const float d = clampf (mDepth + aDepth * u + dDepth * w, 0.0f, 1.0f);
        const float h = clampf (mShape + aShape * u + dShape * w, 0.0f, 1.0f);
        const float mo = aMorph == 0.0f && dMorph == 0.0f ? mMorph : clampf (mMorph + 8.0f * aMorph * u + 8.0f * dMorph * w, kMorphLo, kMorphHi);
        const Route v = route (mo, d);

        // ---- phases (through zero under FM)
        const double step = (double) inc * (double) (1.0f + fmDeep * (u - ufgMean) + fmDeepD * (w - dsMean));
        if (damp > 0.0f && ufg.began != Ufg::None)
        {
            // where both phases are, against where they would be had they started with the UFG (counted to the nearest cycle)
            const double at = (ufg.ago - 1.0) * step, amount = (double) std::min (1.0f, 4.0f * damp);
            const double a = ph - at, b = psi - at * (double) stretch;
            pullPh = -amount * (a - std::floor (a + 0.5));
            pullPsi = -amount * (b - std::floor (b + 0.5));
            pullSoft = ufg.began == Ufg::Triggered;
        }
        if (pullPh != 0.0 || pullPsi != 0.0)
        {
            const double a = pullPh * (double) pullRate, b = pullPsi * (double) pullRate;
            ph += a; pullPh -= a;
            psi += b; pullPsi -= b;
            if (std::fabs (pullPh) + std::fabs (pullPsi) < 1.0e-8) pullPh = pullPsi = 0.0;
        }
        ph = wrap1 (ph + step);
        psi = wrap1 (psi + (double) stretch * step);
        bias = wrap1 (bias + (double) biasInc);
        mod.advance (modInc * (double) (1.0f + modFm * (u - ufgMean) + modFmD * (w - dsMean)));

        // ---- Mod, phase-modulated by the OSC's output (XPM)
        float cross = 0.0f;
        if (v.xpm > 0.0f)
            cross = v.xpm * kRad * fCross.lp (lastSine, prewarp (std::min (modMean * std::exp2 (v.xCut), 12000.0f) * osStep));
        crossNow = (double) cross;
        m = mod.wave (cross, fades, 0.0f);

        // ---- phase modulation of the OSC, held inside the audible band
        float pm = 0.0f;
        if (v.mpm > 0.0f)
        {
            const float most = std::max (0.0f, (18000.0f - osc * (1.0f + s * 8.0f * stretch)) / std::max (20.0f, modMean) - 1.0f);
            pm = std::min (v.mpm, most) * fMod.lp (m, prewarp (std::min (modMean * std::exp2 (v.mCut), 14000.0f) * osStep));
        }
        else fMod.s = m;
        float self = 0.0f;
        if (v.fb > 0.0f)
            self = v.fb * fFb.lp (lastSine, prewarp (std::min (osc * std::exp2 (v.fbCut), 12000.0f) * osStep));

        // ---- Shift: harmonics n and n + 1, blended
        const float kPos = std::min (s * (17.0f * s + 8.0f), topShift);
        const int n = (int) kPos;
        float f = kPos - (float) n;
        f = f * f * (3.0f - 2.0f * f);
        const float base = (float) ph;
        const float t1 = base + (float) n * (float) psi + kRad * (pm * (n > 0 ? 0.8f * std::sqrt (1.0f + (float) n) : 1.0f) + self);
        float sS, sC, t2 = 0.0f, blend = 1.0f;
        if (f <= 0.0f) { sS = sin1 (t1); sC = cos1 (t1); }
        else
        {
            t2 = base + (float) (n + 1) * (float) psi + kRad * (pm * 0.8f * std::sqrt (2.0f + (float) n) + self);
            blend = lerp (1.0f, 1.0f / std::sqrt ((1.0f - f) * (1.0f - f) + f * f), 0.7f);
            sS = blend * ((1.0f - f) * sin1 (t1) + f * sin1 (t2));
            sC = blend * ((1.0f - f) * cos1 (t1) + f * cos1 (t2));
        }

        // ---- Shape: that sine and cosine become the angle of a second pair, at a harmonic that climbs with Shape
        yS = sS; yC = sC;
        if (h > 0.0f)
        {
            const float mk = std::min (h * h * 11.0f, topFold);
            const int j = (int) mk;
            float g = mk - (float) j;
            g = g * g * (3.0f - 2.0f * g);
            const float angle = kRad * (0.6f + 2.2f * std::min (1.0f, 2.0f * h));
            const float wet = 0.85f * smooth01 (4.0f * h);
            const float b1 = base + (float) j * (float) psi + kRad * (pm + self) + (float) bias, b2 = b1 + (float) psi;
            float mS = sS, mC = sC, reach = 1.0f;
            if (stretch != 1.0f)
            {
                // stretched, that angle turns at the spacing's speed, so every harmonic of the fold stays on 1 + Stretch x n
                const float away = (float) (psi - ph);
                // (and turns less far where that would leave the audible band)
                const float room1 = 20000.0f / (osc * (1.0f + kPos)) - 1.0f, room = std::max (0.0f, (room1 + 1.0f) / stretch - 1.0f);
                if (room1 > 0.0f) reach = std::min (1.0f, std::max (room * (1.0f / 3.0f), room / room1));
                mS = sin1 (t1 + away); mC = cos1 (t1 + away);
                if (f > 0.0f)
                {
                    mS = blend * ((1.0f - f) * mS + f * sin1 (t2 + away));
                    mC = blend * ((1.0f - f) * mC + f * cos1 (t2 + away));
                }
            }
            const float aS = angle * reach * mS, aC = angle * reach * mC;
            const float gain = 1.0f / std::sqrt ((1.0f - g) * (1.0f - g) + g * g);
            const float fS = gain * ((1.0f - g) * sin1 (b1 + aS) + g * sin1 (b2 + aS));
            const float fC = gain * ((1.0f - g) * cos1 (b1 + aC) + g * cos1 (b2 + aC));
            yS = lerp (sS, fS, wet);
            yC = lerp (sC, fC, wet);
        }
        lastSine = clampf (yS, -1.5f, 1.5f);

        // ---- levels; Damped / Pulsar also hands the OSC's level to the UFG
        const float open = 1.0f - damp + damp * u;
        float L = lOsc * yS * open, R = lOsc * yC * open;
        if (lMod > 0.0f) { L += lMod * m; R += lMod * mod.wave (cross, fades, 0.25f); }
        if (lUfg > 0.0f) { L += lUfg * 1.4f * u; R += lUfg * 1.4f * u; }
        if (joinNext) { joinL = rawL - L * amp; joinR = rawR - R * amp; joinNext = false; }
        rawL = L * amp + joinL; rawR = R * amp + joinR;
        joinL *= joinDecay; joinR *= joinDecay;
        bufL[k] = rawL; bufR[k] = rawR;
        modulo = u;
    }
    if (std::fabs (joinL) + std::fabs (joinR) < 1.0e-7f) joinL = joinR = 0.0f;

    left  = decim[decimIdx][0].process (bufL) * kOutGain * vol;
    right = decim[decimIdx][1].process (bufR) * kOutGain * vol;

    if (scopeActive.load (std::memory_order_relaxed))
    {
        const int w = scopeWrite.load (std::memory_order_relaxed);
        scope[ScopeSine][w] = yS;
        scope[ScopeCosine][w] = yC;
        scope[ScopeMod][w] = m;
        scopeWrite.store ((w + 1) % kScopeSize, std::memory_order_release);
    }
    shownOsc.store (osc, std::memory_order_relaxed);
    shownMod.store (modMean, std::memory_order_relaxed);
    shownMorph.store (clampf (mMorph + 8.0f * aMorph * modulo + 8.0f * dMorph * dsNow, kMorphLo, kMorphHi), std::memory_order_relaxed);
}

// ------------------------------------------------------------------------------------------------ the whole thing

void Engine::process (float* const* out, int numChannels, int numSamples)
{
    float peak = 0.0f;
    bool any = false;
    for (int i = 0; i < numSamples; ++i)
    {
        // A change of Quality: fade out, change over, let the new filter fill, fade in.
        const int want = factorFor (params.quality);
        if (want != factor)
        {
            qGain = std::max (0.0f, qGain - qStep);
            if (qGain <= 0.0f)
            {
                setFactor (want);
                for (auto& d : decim[decimIdx]) d.reset();
                qHold = decim[decimIdx][0].numTaps() / factor + 1;
            }
        }
        else if (qHold > 0) --qHold;
        else if (qGain < 1.0f) qGain = std::min (1.0f, qGain + qStep);

        const bool sounding = params.drone || gate || amp > 0.0f;
        const bool tail = ! sounding && (std::fabs (dcY[0]) + std::fabs (dcY[1]) > 1.0e-7);
        live = sounding || tail;
        // New steps are made from the Mod, so it is worked out for one sample even while nothing sounds.
        const bool wantsNew = (params.newStep && ! newStepWas) || (params.newAll && ! newAllWas);
        if (wantsNew && ! live && ! scopeActive.load (std::memory_order_relaxed)) snapControls();
        float l = 0.0f, r = 0.0f;
        if (live || wantsNew || scopeActive.load (std::memory_order_relaxed)) { renderSample (l, r); any = true; }
        else tickIdle();

        // DC removal
        const double x[2] = { (double) l, (double) r };
        float y[2];
        for (int c = 0; c < 2; ++c)
        {
            dcY[c] = x[c] - dcX[c] + dcR * dcY[c];
            if (std::fabs (dcY[c]) < 1.0e-12) dcY[c] = 0.0;
            dcX[c] = x[c];
            y[c] = (float) dcY[c] * qGain;
        }
        // The safety limiter: at once down, slowly up again, both sides together. It does nothing below -1 dBFS.
        const float loud = std::max (std::fabs (y[0]), std::fabs (y[1]));
        limiter += limRelease * (1.0f - limiter);
        if (limiter > 0.99999f) limiter = 1.0f;
        if (! (loud < 1.0e6f)) { reset(); y[0] = y[1] = 0.0f; }           // (never happens; a last line of defence)
        else if (loud * limiter > kCeiling) limiter = kCeiling / loud;
        const float a = clampf (y[0] * limiter, -kCeiling, kCeiling), b = clampf (y[1] * limiter, -kCeiling, kCeiling);
        peak = std::max (peak, std::max (std::fabs (a), std::fabs (b)));
        if (numChannels > 1) { out[0][i] = a; out[1][i] = b; }
        else out[0][i] = 0.70710678f * (a + b) > kCeiling ? kCeiling : std::max (-kCeiling, 0.70710678f * (a + b));
    }
    if (keepSteps && stepsEdited) ds.keepSteps();
    if (keepWindow && windowMoved) ds.keepWindow();
    if (numSamples > 0) keepSteps = keepWindow = stepsEdited = windowMoved = false;
    showPattern();
    running.store (any, std::memory_order_relaxed);
    shownUfg.store (std::exp2 (sUfg.v), std::memory_order_relaxed);
    shownPhase.store (ufg.running ? (float) ufg.phase : -1.0f, std::memory_order_relaxed);
    if (peak > outPeak.load (std::memory_order_relaxed)) outPeak.store (peak, std::memory_order_relaxed);
}

void Engine::scopeCopy (int which, float* dst, int n, int end) const
{
    if (end < 0) end = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        dst[i] = scope[which][((end - n + i) % kScopeSize + kScopeSize) % kScopeSize];
}
}
