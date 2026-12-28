#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
using namespace juce;

static const char* sections[] = {"FM","Synth","Arp","Laser","Rap","Robot","Texture","Atmos","Pad"};
static const char* names[] = {
 "Anvil Quartz Venom Cobalt Mantis Hex Razor Ion Cipher Talon Flux Onyx Viper Shard Gamma",
 "Pharaoh Comet Dynamo Falcon Ember Kraken Nova Rift Titan Mirage Saber Vortex Halo Jolt Obelisk",
 "Firefly Spiral Lotus Prism Cascade Orbit Sitar Koi Pixel Aurora Ripple Glint Monsoon Helix Zephyr",
 "Zap Phaser Raygun Photon Beam Pulsar Strobe Lance Arc Quasar Needle Blink Tracer Volt Nebula",
 "Yo Hey Uh Ha Wub Brr Ayy Skrr Woah Huh Grr Yeah Ooh Bap Doh",
 "Servo Droid Relay Cyborg Modem Piston Android Gear Binary Sentry Mecha Byte Clank Unit Core",
 "Gravel Static Silk Rust Swarm Foil Ash Grain Hive Scales Crackle Sand Fizz Moss Shatter",
 "Cavern Tundra Void Temple Canopy Abyss Dune Eclipse Glacier Marsh Summit Fog Reef Cosmos Dusk",
 "Velvet Solace Amber Horizon Lull Seraph Drift Opal Bloom Haze Mantra Tide Dawn Ether Sable"};
static const StringArray seqNames = StringArray::fromTokens("Spinal Gallop Offbeat Machine Tresillo Stutter Skipper Triplex Half Breaker Fuse Morse Clave Swarm Pulse Mirror Ladder Ghost Twin Prime Cascade Limp Drill Echoes Zigzag Vault Sprint Tangle Lurch Rain Hammer Finale", " ", "");
static const StringArray seqs = StringArray::fromTokens("x..xx..xx..xx.x. x.xxx.xxx.xxx.xx ..x...x...x...x. xxxxxxxxxxxxxxxx x..x..x.x..x..x. xx......xxxx.... x.x..x.x..x.xx.. xx.xx.xx.xx.xx.x x.......x....... x..x....x.x..x.. x.......xxxxxxxx xxx.x.xxx...x.x. x..x..x...x.x... .xxx.xxx.xxx.xxx x...x...x...x... xx.x....x.xx.... x...x.x.x.xxxxxx .....x.....x..x. xx..xx..xx..xx.. .xx.x.x...x.x... xxxx.xxx..xx...x x..xx.x..x..xx.x x.xx.xx.x.xx.xxx x.....x.....x... x.x.xx.x.x.xx.x. ....xxxx....xxxx xxx.xxx.xxx.xxx. x.xx..x.xx.x..xx xx...x.xx...x.x. .x..x.xx.x...x.x x.x.x.x.x.x.x.x. x..x.xx.xxx.xxxx", " ", "");
static const StringArray shutNames = StringArray::fromTokens("Eighths Sixteenths Triplet Buzz Slow Skip Heartbeat Glass Roll Reverse Dotted Choke Morse Swing Fracture Wall", " ", "");
static const StringArray shuts = StringArray::fromTokens("10 10 110 10101010 1111000 11010 1100100000 100 111011010 0001 111000 100000 1011100 11100 1001011001 1110", " ", "");

struct Preset { String name; float table[2049]; float oct, ratio, fm, dec, sweep, noise, form, att; int root, notes[6]; };
struct Voice { const Preset* p = nullptr; double ph = 0, mph = 0; float freq = 0, low = 0, band = 0; int age = 0, len = 0, att = 1; };

class Aurivolt : public AudioProcessor, private AsyncUpdater
{
public:
    std::vector<Preset> presets;
    AudioProcessorValueTreeState state;
    std::atomic<int> steps { 0 }, stepNow { 0 }, recLen { 0 }, playPos { -1 }, playEnd { 0 }, trig { 0 }, flash { 0 };
    std::atomic<bool> recording { false };
    std::array<std::atomic<float>, 256> scope {};
    AudioBuffer<float> take;
    double sr = 44100;

    Aurivolt() : AudioProcessor (BusesProperties().withOutput ("Out", AudioChannelSet::stereo(), true)),
                 presets (makePresets()), state (*this, nullptr, "STATE", layout())
    { loadSequence (0); }

    static std::vector<Preset> makePresets()
    {
        std::vector<Preset> out (135);
        for (int c = 0; c < 9; ++c)
        {
            auto list = StringArray::fromTokens (names[c], " ", "");
            for (int i = 0; i < 15; ++i)
            {
                auto& p = out[(size_t) (c * 15 + i)];
                Random r (c * 997 + i * 131 + 7);
                auto x = [&r] (float a, float b) { return a + r.nextFloat() * (b - a); };
                p.name = list[i] + " " + sections[c];
                float h[24] = {}, peak = 0;
                for (int k = 1; k < 24; ++k) h[k] = r.nextFloat() < .6f ? r.nextFloat() / std::pow ((float) k, x (.5f, 1.6f)) : 0.0f;
                h[1] = 1;
                for (int n = 0; n < 2048; ++n)
                {
                    float s = 0;
                    for (int k = 1; k < 24; ++k) s += h[k] * std::sin (MathConstants<float>::twoPi * (float) (k * n) / 2048.0f);
                    p.table[n] = s; peak = jmax (peak, std::abs (s));
                }
                for (int n = 0; n < 2048; ++n) p.table[n] /= peak;
                p.table[2048] = p.table[0];
                const float ratios[] = { .5f, 1, 1.5f, 2, 3, 3.5f, 5, 7.01f };
                const int scale[] = { 0, 0, 1, 3, 5, 7, 10, 12 }, roots[] = { 33, 36, 38, 40, 43 };
                p.root = roots[i % 5]; p.oct = 1; p.ratio = ratios[r.nextInt (8)]; p.fm = x (0, 1);
                p.dec = x (.08f, .25f); p.sweep = 1; p.noise = 0; p.form = 0; p.att = .003f;
                for (auto& n : p.notes) n = scale[r.nextInt (8)];
                if (c == 0) p.fm = x (2, 7);
                if (c == 1) p.oct = 2;
                if (c == 2) { p.oct = 4; const int a[] = { 0, 3, 7, 10, 12, 15 }; for (auto& n : p.notes) n = a[r.nextInt (6)]; }
                if (c == 3) { p.oct = 8; p.sweep = r.nextBool() ? x (.03f, .2f) : x (4, 10); p.dec = x (.08f, .4f); }
                if (c == 4) { p.oct = 4; p.form = x (350, 1400); p.sweep = x (.7f, 1.4f); p.att = .02f; }
                if (c == 5) { p.oct = 4; p.ratio = x (.2f, 9); p.fm = x (3, 9); p.sweep = r.nextBool() ? 2.0f : .5f; }
                if (c == 6) { p.noise = 1; p.form = x (400, 7000); p.dec = x (.04f, .5f); }
                if (c == 7) { p.noise = .4f; p.oct = 2; p.att = x (.3f, .9f); p.dec = x (1, 2.5f); p.sweep = x (.8f, 1.2f); }
                if (c == 8) { p.oct = 4; p.att = x (.2f, .6f); p.dec = x (.8f, 2); p.fm = x (0, .4f); }
            }
        }
        return out;
    }

    AudioProcessorValueTreeState::ParameterLayout layout()
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        auto f = [&l] (const char* id, const char* n, float a, float b, float d, float skew = 1.0f)
        { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, n, NormalisableRange<float> (a, b, 0, skew), d)); };
        f ("tempo", "Tempo", 120, 220, 185); f ("cutoff", "Cutoff", 150, 12000, 6000, .4f); f ("reso", "Resonance", .5f, 12, 3);
        f ("fm", "FM Depth", 0, 3, 1); f ("lfor", "LFO Rate", .1f, 20, 4, .5f); f ("lfod", "LFO Depth", 0, 1, .3f);
        f ("gate", "Gate", .2f, 1.5f, .8f); f ("decay", "Decay", .3f, 3, 1); f ("drive", "Drive", 0, 1, .25f);
        f ("delay", "Delay", 0, .8f, .2f); f ("chaos", "Chaos Amt", 0, 1, .4f); f ("vol", "Volume", 0, 1, .7f);
        for (auto* id : { "play", "retr", "chaoson", "shut", "auto", "sync" })
            l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, id, false));
        StringArray pn; for (auto& p : presets) pn.add (p.name);
        auto c = [&l] (const char* id, const char* n, const StringArray& s) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, n, s, 0)); };
        c ("preset", "Preset", pn); c ("seq", "Sequence", seqNames); c ("shp", "Shutter", shutNames);
        return l;
    }

    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }
    void set (const char* id, float v) { auto* p = state.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    void loadSequence (int i) { int m = 0; for (int s = 0; s < 16; ++s) if (seqs[i][s] == 'x') m |= 1 << s; steps = m; lastSeq = i; }

    void randomize()
    {
        Random r;
        set ("preset", (float) r.nextInt (135)); set ("seq", (float) r.nextInt (32));
        for (auto* id : { "cutoff", "reso", "fm", "lfor", "lfod", "gate", "drive", "delay" })
            state.getParameter (id)->setValueNotifyingHost (.1f + .7f * r.nextFloat());
    }
    void surprise()
    {
        Random r; randomize();
        for (auto* id : { "retr", "chaoson", "shut" }) set (id, r.nextBool() ? 1.0f : 0.0f);
        set ("shp", (float) r.nextInt (16)); set ("tempo", 150.0f + (float) r.nextInt (60)); set ("play", 1);
    }

    void prepareToPlay (double rate, int block) override
    {
        sr = rate; playPos = -1; recording = false; recLen = 0;
        take.setSize (1, (int) (sr * 180)); echo.assign ((size_t) sr, 0.0f);
        filter.prepare ({ sr, (uint32) block, 1 }); filter.reset();
        for (auto& v : voices) v.p = nullptr;
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override
    { return b.getMainOutputChannelSet() == AudioChannelSet::stereo() || b.getMainOutputChannelSet() == AudioChannelSet::mono(); }

    void start (const Preset& p, int semi, float seconds)
    {
        auto& v = voices[(size_t) (nextVoice++ % voices.size())];
        v = Voice(); v.p = &p;
        v.freq = (float) (440.0 * std::pow (2.0, (p.root + semi - 69) / 12.0)) * p.oct;
        v.att = jmax (1, (int) (p.att * sr));
        v.len = v.att + (int) (jmax (.02f, seconds * get ("decay")) * sr);
    }

    float render (Voice& v, float fmDepth)
    {
        if (v.p == nullptr) return 0;
        const auto& p = *v.p;
        float t = (float) v.age / (float) v.len;
        float env = v.age < v.att ? (float) v.age / (float) v.att : std::pow (.002f, (float) (v.age - v.att) / (float) (v.len - v.att));
        float f = v.freq * std::pow (p.sweep, t);
        float mod = std::sin ((float) (v.mph * MathConstants<double>::twoPi));
        v.mph += v.freq * p.ratio / sr; v.mph -= std::floor (v.mph);
        v.ph += (f + mod * v.freq * p.fm * fmDepth) / sr; v.ph -= std::floor (v.ph);
        float s = p.noise < 1 ? p.table[jlimit (0, 2047, (int) (v.ph * 2048))] : 0.0f;
        if (p.noise > 0) s += p.noise * (rnd.nextFloat() * 2 - 1);
        if (p.form > 0)
        {
            float k = 2 * std::sin (MathConstants<float>::pi * jmin (p.form * (1 + .8f * t), (float) sr / 7) / (float) sr);
            v.low += k * v.band; v.band += k * (s - v.low - .17f * v.band); s = v.band * .4f;
        }
        if (++v.age >= v.len) v.p = nullptr;
        return s * env * .45f;
    }

    void processBlock (AudioBuffer<float>& buf, MidiBuffer& midi) override
    {
        ScopedNoDenormals noDenormals;
        buf.clear();
        int seq = (int) get ("seq"); if (seq != lastSeq) loadSequence (seq);
        const auto& p = presets[(size_t) get ("preset")];
        const auto& shutter = shuts[(int) get ("shp")];
        double bpm = get ("tempo");
        bool play = get ("play") > .5f;
        if (get ("sync") > .5f)
            if (auto* head = getPlayHead())
                if (auto pos = head->getPosition())
                { if (auto b = pos->getBpm()) bpm = *b; play = pos->getIsPlaying(); }
        const int stepLen = (int) (sr * 15.0 / bpm);
        const float chaos = get ("chaoson") > .5f ? get ("chaos") : 0.0f, fm = get ("fm"), drive = 1 + get ("drive") * 25,
                    cutoff = get ("cutoff"), depth = get ("lfod"), send = get ("delay"), vol = get ("vol"), gate = get ("gate");
        const bool retr = get ("retr") > .5f, shutOn = get ("shut") > .5f;
        filter.setResonance (get ("reso"));
        const int delayLen = jlimit (1, (int) echo.size() - 1, stepLen * 3);
        for (const auto m : midi)
            if (m.getMessage().isNoteOn()) start (p, m.getMessage().getNoteNumber() - 60, .3f + p.dec);
        if (trig.exchange (0) > 0) { start (p, p.notes[rnd.nextInt (6)], .3f + p.dec); flash = 10; }

        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            if (! play) { pos = 0; step = 0; }
            else
            {
                const int s = step % 16;
                if (pos == 0)
                {
                    on = ((steps.load() >> s) & 1) != 0 || rnd.nextFloat() < chaos * .3f;
                    note = p.notes[s % 6] + (rnd.nextFloat() < chaos * .5f ? 12 : 0);
                    stepNow = s; if (on) flash = 6;
                }
                const int ratchet = retr ? (s % 4 == 3 ? 4 : 2) : 1;
                if (on && pos % jmax (1, stepLen / ratchet) == 0 && pos / jmax (1, stepLen / ratchet) < ratchet)
                    start (p, note, (float) stepLen / (float) sr * gate / (float) ratchet + p.dec * (p.att > .1f ? 1.0f : .3f));
                if (++pos >= stepLen)
                { pos = 0; if (s == 15 && get ("auto") > .5f) triggerAsyncUpdate(); ++step; }
            }
            float x = 0; for (auto& v : voices) x += render (v, fm);
            x = std::tanh (x * drive) / std::tanh (drive);
            if (i % 32 == 0)
            {
                float lfo = std::sin ((float) (lfoPhase * MathConstants<double>::twoPi));
                filter.setCutoffFrequency (jlimit (40.0f, (float) sr * .45f, cutoff * (1 + lfo * depth * .8f)));
            }
            lfoPhase += get ("lfor") / sr; lfoPhase -= std::floor (lfoPhase);
            x = filter.processSample (0, x);
            float target = 1;
            if (shutOn && play) target = shutter[((step * 8 + pos * 8 / stepLen) % shutter.length())] == '1' ? 1.0f : 0.0f;
            shutGain += .02f * (target - shutGain); x *= shutGain;
            const int size = (int) echo.size();
            float d = echo[(size_t) ((write + size - delayLen) % size)];
            echo[(size_t) write] = x * send + d * .45f; write = (write + 1) % size;
            float y = std::tanh ((x + d) * vol);
            if (recording && recLen < take.getNumSamples()) take.setSample (0, recLen++, y);
            int at = playPos.load();
            if (at >= 0 && ! recording)
            { if (at < playEnd) { y = take.getSample (0, at); playPos = at + 1; } else playPos = -1; }
            for (int c = 0; c < buf.getNumChannels(); ++c) buf.setSample (c, i, y);
            if (i % 4 == 0) scope[(size_t) (scopeAt++ & 255)] = y;
        }
    }

    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "Aurivolt"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock& d) override
    {
        auto tree = state.copyState(); tree.setProperty ("steps", steps.load(), nullptr);
        if (auto xml = tree.createXml()) copyXmlToBinary (*xml, d);
    }
    void setStateInformation (const void* d, int n) override
    {
        if (auto xml = getXmlFromBinary (d, n))
        {
            auto tree = ValueTree::fromXml (*xml); state.replaceState (tree);
            lastSeq = (int) get ("seq"); steps = (int) tree.getProperty ("steps", steps.load());
        }
    }

private:
    void handleAsyncUpdate() override { set ("preset", (float) (((int) get ("preset") / 15) * 15 + Random::getSystemRandom().nextInt (15))); }
    std::array<Voice, 32> voices;
    std::vector<float> echo;
    dsp::StateVariableTPTFilter<float> filter;
    Random rnd;
    double lfoPhase = 0;
    float shutGain = 1;
    int pos = 0, step = 0, note = 0, write = 0, scopeAt = 0, lastSeq = 0;
    size_t nextVoice = 0;
    bool on = false;
};

struct Gold : LookAndFeel_V4
{
    Gold()
    {
        setColour (TextButton::buttonColourId, Colour (0xff1b1204));
        setColour (TextButton::buttonOnColourId, Colour (0xffffc933));
        setColour (TextButton::textColourOffId, Colour (0xfffff0a8));
        setColour (TextButton::textColourOnId, Colours::black);
        setColour (ComboBox::backgroundColourId, Colour (0xff1b1204));
        setColour (PopupMenu::backgroundColourId, Colour (0xff1b1204));
        setColour (Slider::textBoxTextColourId, Colour (0xfffff0a8));
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float t, float a, float b, Slider&) override
    {
        auto r = Rectangle<int> (x, y, w, h).toFloat().withSizeKeepingCentre ((float) jmin (w, h) - 6, (float) jmin (w, h) - 6);
        g.setColour (Colours::black); g.fillEllipse (r);
        g.setColour (Colour (0xffffc933)); g.drawEllipse (r, 3);
        auto c = r.getCentre(); float an = a + t * (b - a), len = r.getWidth() * .42f;
        g.drawLine (c.x, c.y, c.x + len * std::sin (an), c.y - len * std::cos (an), 3);
    }
};

class Editor : public AudioProcessorEditor, private Timer
{
public:
    explicit Editor (Aurivolt& a) : AudioProcessorEditor (a), au (a)
    {
        setLookAndFeel (&gold);
        const char* ids[] = { "tempo","cutoff","reso","fm","lfor","lfod","gate","decay","drive","delay","chaos","vol" };
        for (int i = 0; i < 12; ++i)
        {
            auto& s = knobs[i];
            s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16); addAndMakeVisible (s);
            knobAtt.add (new AudioProcessorValueTreeState::SliderAttachment (au.state, ids[i], s));
            labels[i].setText (au.state.getParameter (ids[i])->getName (20), dontSendNotification);
            labels[i].setJustificationType (Justification::centred); addAndMakeVisible (labels[i]);
        }
        for (int i = 0; i < 135; ++i)
        {
            if (i % 15 == 0) boxes[0].addSectionHeading (sections[i / 15]);
            boxes[0].addItem (au.presets[(size_t) i].name, i + 1);
        }
        boxes[1].addItemList (seqNames, 1); boxes[2].addItemList (shutNames, 1);
        const char* bid[] = { "preset", "seq", "shp" };
        for (int i = 0; i < 3; ++i) { addAndMakeVisible (boxes[i]); boxAtt.add (new AudioProcessorValueTreeState::ComboBoxAttachment (au.state, bid[i], boxes[i])); }
        const char* tid[] = { "play","retr","chaoson","shut","auto","sync" };
        const char* tn[] = { "PLAY","RETRIGGER","CHAOS","SHUTTER","AUTO MORPH","DAW SYNC" };
        for (int i = 0; i < 6; ++i)
        {
            toggles[i].setButtonText (tn[i]); toggles[i].setClickingTogglesState (true); addAndMakeVisible (toggles[i]);
            togAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (au.state, tid[i], toggles[i]));
        }
        const char* an[] = { "TRIGGER","RANDOMIZE","SURPRISE","RECORD","SAVE WAV" };
        for (int i = 0; i < 5; ++i) { acts[i].setButtonText (an[i]); addAndMakeVisible (acts[i]); }
        acts[0].onClick = [this] { au.trig = 1; };
        acts[1].onClick = [this] { au.randomize(); };
        acts[2].onClick = [this] { au.surprise(); };
        acts[3].onClick = [this]
        {
            if (au.recording) { au.recording = false; return; }
            au.playPos = -1; au.recLen = 0; au.recording = true; au.set ("play", 1);
        };
        acts[4].onClick = [this] { save(); };
        for (int i = 0; i < 16; ++i)
        {
            stepB[i].onClick = [this, i] { au.steps ^= (1 << i); };
            pads[i].setButtonText ("CHOP " + String (i + 1));
            pads[i].onClick = [this, i]
            {
                if (au.recording) return;
                const int slice = au.recLen / 16;
                au.playPos = -1; au.playEnd = slice * (i + 1); au.playPos = slice * i;
            };
            addAndMakeVisible (stepB[i]); addAndMakeVisible (pads[i]);
        }
        setSize (900, 680); startTimerHz (30);
    }
    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0xff0c0802));
        const Point<float> c (450, 215);
        g.setGradientFill (ColourGradient (Colour (0xff4a3205), c.x, c.y, Colour (0xff0c0802), c.x, c.y + 230, true));
        g.fillEllipse (c.x - 190, c.y - 190, 380, 380);
        g.setColour (Colour (0xffffc933)); g.setFont (30.0f);
        g.drawText ("AURIVOLT", 0, 2, getWidth(), 30, Justification::centred);
        g.drawEllipse (c.x - 180, c.y - 180, 360, 360, 3);
        Path wave;
        for (int i = 0; i <= 256; ++i)
        {
            float a = MathConstants<float>::twoPi * (float) i / 256, r = 125 + au.scope[(size_t) (i & 255)].load() * 55;
            auto p = c + Point<float> (std::cos (a), std::sin (a)) * r;
            if (i == 0) wave.startNewSubPath (p); else wave.lineTo (p);
        }
        g.setColour (Colour (0xfffff0a8)); g.strokePath (wave, PathStrokeType (2));
        if (au.flash > 0)
        {
            --au.flash; Random r;
            for (int b = 0; b < 3; ++b)
            {
                float a = r.nextFloat() * MathConstants<float>::twoPi; Path bolt; bolt.startNewSubPath (c);
                for (int d = 25; d <= 175; d += 25)
                { float j = a + r.nextFloat() * .36f - .18f; bolt.lineTo (c + Point<float> (std::cos (j), std::sin (j)) * (float) d); }
                g.strokePath (bolt, PathStrokeType (1 + r.nextFloat() * 2));
            }
        }
        g.setFont (18.0f);
        g.drawText (au.presets[(size_t) au.get ("preset")].name, 300, 205, 300, 22, Justification::centred);
    }

    void resized() override
    {
        for (int i = 0; i < 12; ++i)
        {
            const int x = i < 6 ? 20 + (i % 2) * 100 : 680 + (i % 2) * 100, y = 40 + ((i % 6) / 2) * 120;
            labels[i].setBounds (x, y, 100, 18); knobs[i].setBounds (x, y + 18, 100, 90);
        }
        for (int i = 0; i < 3; ++i) boxes[i].setBounds (20 + i * 290, 405, 280, 30);
        for (int i = 0; i < 6; ++i) toggles[i].setBounds (20 + i * 145, 445, 135, 34);
        for (int i = 0; i < 5; ++i) acts[i].setBounds (20 + i * 174, 487, 164, 34);
        for (int i = 0; i < 16; ++i)
        {
            stepB[i].setBounds (20 + i * 54, 535, 50, 50);
            pads[i].setBounds (20 + (i % 8) * 108, 595 + (i / 8) * 40, 104, 36);
        }
    }

private:
    void timerCallback() override
    {
        for (int i = 0; i < 16; ++i)
        {
            stepB[i].setToggleState (((au.steps.load() >> i) & 1) != 0, dontSendNotification);
            stepB[i].setButtonText (au.stepNow == i && au.get ("play") > .5f ? "*" : String (i + 1));
            pads[i].setEnabled (! au.recording && au.recLen > 0);
        }
        acts[3].setButtonText (au.recording ? "STOP " + String ((int) (au.recLen / au.sr)) + " s" : String ("RECORD"));
        if (au.recording && au.recLen >= au.take.getNumSamples()) au.recording = false;
        acts[4].setEnabled (! au.recording && au.recLen > 0);
        repaint();
    }
    void save()
    {
        chooser = std::make_unique<FileChooser> ("Save take", File::getSpecialLocation (File::userMusicDirectory).getChildFile ("aurivolt-take.wav"), "*.wav");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
            [this] (const FileChooser& fc)
            {
                auto f = fc.getResult(); if (f == File()) return;
                f.deleteFile();
                auto out = f.createOutputStream(); if (out == nullptr) return;
                WavAudioFormat wav;
                std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (out.get(), au.sr, 1, 24, {}, 0));
                if (w != nullptr) { out.release(); w->writeFromAudioSampleBuffer (au.take, 0, au.recLen); }
            });
    }
    Aurivolt& au;
    Gold gold;
    Slider knobs[12];
    Label labels[12];
    ComboBox boxes[3];
    TextButton toggles[6], acts[5], stepB[16], pads[16];
    OwnedArray<AudioProcessorValueTreeState::SliderAttachment> knobAtt;
    OwnedArray<AudioProcessorValueTreeState::ComboBoxAttachment> boxAtt;
    OwnedArray<AudioProcessorValueTreeState::ButtonAttachment> togAtt;
    std::unique_ptr<FileChooser> chooser;
};

AudioProcessorEditor* Aurivolt::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Aurivolt(); }
