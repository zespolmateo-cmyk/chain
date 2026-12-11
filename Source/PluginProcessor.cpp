#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace mateo;

MateoAudioProcessor::MateoAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            raw[rp->getParameterID().toStdString()] = apvts.getRawParameterValue (rp->getParameterID());

    for (auto& i : modulePresetIdx) i = -1;
    analyzerFifo.setSize (32768);
    scopeFifo.setSize (8192);
}

bool MateoAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void MateoAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentRate = sampleRate;
    work.setSize (2, maxChunk);
    fade.setSize (2, maxChunk);

    heat.prepare (sampleRate, maxChunk);
    shape.prepare (sampleRate);
    glue.prepare (sampleRate);
    multi.prepare (sampleRate, maxChunk);
    motion.prepare (sampleRate);
    echo.prepare (sampleRate);
    space.prepare (sampleRate);
    image.prepare (sampleRate, maxChunk);
    finish.prepare (sampleRate);
    loudness.prepare (sampleRate);

    inGainS.reset (sampleRate, 0.03);
    outGainS.reset (sampleRate, 0.03);
    inGainS.setCurrentAndTargetValue (dbToGain (rv ("in_gain")));
    outGainS.setCurrentAndTargetValue (dbToGain (rv ("out_gain")));

    for (int m = 0; m < numModules; ++m) wasOn[m] = rb (moduleInfo (m).onParam);
    setLatencySamples (finish.getLatency());
}

template <typename ProcessFn, typename ResetFn>
void MateoAudioProcessor::runModule (int index, bool on, int n, ProcessFn&& process, ResetFn&& reset)
{
    if (! on && ! wasOn[index]) return;
    if (on && wasOn[index]) { process(); return; }

    // switching on or off: short crossfade, so there is no click
    fade.copyFrom (0, 0, work, 0, 0, n);
    fade.copyFrom (1, 0, work, 1, 0, n);
    if (on) reset();
    process();
    for (int c = 0; c < 2; ++c)
    {
        float* w = work.getWritePointer (c);
        const float* d = fade.getReadPointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) / (float) n;
            const float g = on ? t : 1.0f - t;
            w[i] = d[i] + (w[i] - d[i]) * g;
        }
    }
    wasOn[index] = on;
}

void MateoAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int total = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, total);
    if (numIn == 0 || numOut == 0 || total == 0) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 1.0) currentBpm.store (*bpm);

    // ---- gather parameters once per block
    Heat::Params hp;
    hp.type = (int) rv ("heat_type");
    hp.drive = rv ("heat_drive") * 0.01f;
    hp.tilt = rv ("heat_tilt") * 0.01f;
    hp.weight = rv ("heat_weight") * 0.01f;
    hp.overtones = rv ("heat_overtones") * 0.01f;
    hp.mix = rv ("heat_mix") * 0.01f;
    hp.character = (int) rv ("heat_char");
    hp.match = rb ("heat_match");

    Shape::Params sp;
    {
        static const char* on[5]   = { "eq_b1_on", "eq_b2_on", "eq_b3_on", "eq_b4_on", "eq_b5_on" };
        static const char* ty[5]   = { "eq_b1_type", "eq_b2_type", "eq_b3_type", "eq_b4_type", "eq_b5_type" };
        static const char* fr[5]   = { "eq_b1_freq", "eq_b2_freq", "eq_b3_freq", "eq_b4_freq", "eq_b5_freq" };
        static const char* ga[5]   = { "eq_b1_gain", "eq_b2_gain", "eq_b3_gain", "eq_b4_gain", "eq_b5_gain" };
        static const char* qq[5]   = { "eq_b1_q", "eq_b2_q", "eq_b3_q", "eq_b4_q", "eq_b5_q" };
        for (int b = 0; b < 5; ++b)
        {
            sp.bands[b].on = rb (on[b]);
            sp.bands[b].type = (int) rv (ty[b]);
            sp.bands[b].freq = rv (fr[b]);
            sp.bands[b].gain = rv (ga[b]);
            sp.bands[b].q = rv (qq[b]);
        }
        sp.hpfOn = rb ("eq_hpf_on"); sp.hpfFreq = rv ("eq_hpf_freq"); sp.hpfSlope = (int) rv ("eq_hpf_slope");
        sp.lpfOn = rb ("eq_lpf_on"); sp.lpfFreq = rv ("eq_lpf_freq"); sp.lpfSlope = (int) rv ("eq_lpf_slope");
        sp.air = rv ("eq_air") * 0.01f;
        sp.sub = rv ("eq_sub") * 0.01f;
    }

    Glue::Params gp;
    gp.thresh = rv ("comp_thresh"); gp.ratio = rv ("comp_ratio"); gp.attack = rv ("comp_attack");
    gp.release = rv ("comp_release"); gp.makeup = rv ("comp_makeup"); gp.mix = rv ("comp_mix") * 0.01f;
    gp.limit = rb ("comp_limit");

    Multi6::Params mp;
    {
        static const char* x[5] = { "mb_x1", "mb_x2", "mb_x3", "mb_x4", "mb_x5" };
        static const char* th[6] = { "mb_b1_thresh", "mb_b2_thresh", "mb_b3_thresh", "mb_b4_thresh", "mb_b5_thresh", "mb_b6_thresh" };
        static const char* ra[6] = { "mb_b1_ratio", "mb_b2_ratio", "mb_b3_ratio", "mb_b4_ratio", "mb_b5_ratio", "mb_b6_ratio" };
        static const char* ga[6] = { "mb_b1_gain", "mb_b2_gain", "mb_b3_gain", "mb_b4_gain", "mb_b5_gain", "mb_b6_gain" };
        static const char* at[6] = { "mb_b1_attack", "mb_b2_attack", "mb_b3_attack", "mb_b4_attack", "mb_b5_attack", "mb_b6_attack" };
        static const char* re[6] = { "mb_b1_release", "mb_b2_release", "mb_b3_release", "mb_b4_release", "mb_b5_release", "mb_b6_release" };
        static const char* so[6] = { "mb_b1_solo", "mb_b2_solo", "mb_b3_solo", "mb_b4_solo", "mb_b5_solo", "mb_b6_solo" };
        for (int k = 0; k < 5; ++k) mp.xover[k] = rv (x[k]);
        for (int b = 0; b < 6; ++b)
        {
            mp.bands[b].thresh = rv (th[b]); mp.bands[b].ratio = rv (ra[b]); mp.bands[b].gain = rv (ga[b]);
            mp.bands[b].attack = rv (at[b]); mp.bands[b].release = rv (re[b]); mp.bands[b].solo = rb (so[b]);
        }
    }

    Motion::Params op;
    op.type = (int) rv ("mod_type"); op.rate = rv ("mod_rate"); op.depth = rv ("mod_depth") * 0.01f;
    op.feedback = rv ("mod_fb") * 0.01f; op.mix = rv ("mod_mix") * 0.01f;

    Echo::Params ep;
    ep.sync = rb ("dly_sync"); ep.timeMs = rv ("dly_time"); ep.div = (int) rv ("dly_div");
    ep.feedback = rv ("dly_fb") * 0.01f; ep.mix = rv ("dly_mix") * 0.01f; ep.pingpong = rb ("dly_pingpong");
    ep.lowCut = rv ("dly_lowcut"); ep.highCut = rv ("dly_highcut"); ep.tone = rv ("dly_tone") * 0.01f;
    ep.drive = rv ("dly_drive") * 0.01f; ep.wow = rv ("dly_wow") * 0.01f; ep.wowRate = rv ("dly_wowrate");
    ep.offsetMs = rv ("dly_offset"); ep.width = rv ("dly_width") * 0.01f; ep.duck = rv ("dly_duck") * 0.01f;
    ep.duckRel = rv ("dly_duckrel"); ep.bpm = currentBpm.load();

    Space::Params qp;
    qp.type = (int) rv ("rev_type"); qp.decay = rv ("rev_decay"); qp.predelay = rv ("rev_predelay");
    qp.damp = rv ("rev_damp") * 0.01f; qp.early = rv ("rev_early") * 0.01f; qp.lowCut = rv ("rev_lowcut");
    qp.mix = rv ("rev_mix") * 0.01f; qp.freeze = rb ("rev_freeze");

    Image::Params ip;
    ip.width = rv ("img_width") * 0.01f; ip.monoBassOn = rb ("img_monobass_on"); ip.monoBassFreq = rv ("img_monobass");
    ip.x1 = rv ("img_x1"); ip.x2 = rv ("img_x2");
    ip.bw[0] = rv ("img_low_w") * 0.01f;  ip.bw[1] = rv ("img_mid_w") * 0.01f;  ip.bw[2] = rv ("img_high_w") * 0.01f;
    ip.pan[0] = rv ("img_low_pan") * 0.01f; ip.pan[1] = rv ("img_mid_pan") * 0.01f; ip.pan[2] = rv ("img_high_pan") * 0.01f;

    Finish::Params fp;
    fp.on = rb ("lim_on"); fp.drive = rv ("lim_drive"); fp.ceiling = rv ("lim_ceiling"); fp.release = rv ("lim_release");

    bool on[numModules];
    for (int m = 0; m < numModules; ++m) on[m] = rb (moduleInfo (m).onParam);

    inGainS.setTargetValue (dbToGain (rv ("in_gain")));
    outGainS.setTargetValue (dbToGain (rv ("out_gain")));

    float inPk[2] {}, outPk[2] {};
    double inSq[2] {}, outSq[2] {};
    double cLR = 0.0, cLL = 0.0, cRR = 0.0;

    for (int start = 0; start < total; start += maxChunk)
    {
        const int n = std::min (maxChunk, total - start);

        work.copyFrom (0, 0, buffer, 0, start, n);
        work.copyFrom (1, 0, buffer, numIn > 1 ? 1 : 0, start, n);

        float* L = work.getWritePointer (0);
        float* R = work.getWritePointer (1);

        for (int i = 0; i < n; ++i)
        {
            inPk[0] = std::max (inPk[0], std::abs (L[i])); inSq[0] += (double) L[i] * L[i];
            inPk[1] = std::max (inPk[1], std::abs (R[i])); inSq[1] += (double) R[i] * R[i];
            const float g = inGainS.getNextValue();
            L[i] *= g; R[i] *= g;
        }

        runModule (modHeat,   on[modHeat],   n, [&] { heat.process (work, n, hp); },   [&] { heat.reset(); });
        runModule (modShape,  on[modShape],  n, [&] { shape.process (work, n, sp); },  [&] { shape.reset(); });
        runModule (modGlue,   on[modGlue],   n, [&] { glue.process (work, n, gp); },   [&] { glue.reset(); });
        runModule (modMulti,  on[modMulti],  n, [&] { multi.process (work, n, mp); },  [&] { multi.reset(); });
        runModule (modMotion, on[modMotion], n, [&] { motion.process (work, n, op); }, [&] { motion.reset(); });
        runModule (modEcho,   on[modEcho],   n, [&] { echo.process (work, n, ep); },   [&] { echo.reset(); });
        runModule (modSpace,  on[modSpace],  n, [&] { space.process (work, n, qp); },  [&] { space.reset(); });
        runModule (modImage,  on[modImage],  n, [&] { image.process (work, n, ip); },  [&] { image.reset(); });
        finish.process (work, n, fp); // always runs: constant latency

        for (int i = 0; i < n; ++i)
        {
            const float g = outGainS.getNextValue();
            L[i] *= g; R[i] *= g;
            outPk[0] = std::max (outPk[0], std::abs (L[i])); outSq[0] += (double) L[i] * L[i];
            outPk[1] = std::max (outPk[1], std::abs (R[i])); outSq[1] += (double) R[i] * R[i];
            cLR += (double) L[i] * R[i]; cLL += (double) L[i] * L[i]; cRR += (double) R[i] * R[i];
        }

        loudness.process (L, R, n);
        const float* stereo[2] = { L, R };
        scopeFifo.push (stereo, n);
        float* mono = fade.getWritePointer (0);
        for (int i = 0; i < n; ++i) mono[i] = 0.5f * (L[i] + R[i]);
        const float* monoPtr[1] = { mono };
        analyzerFifo.push (monoPtr, n);

        if (numOut > 1)
        {
            buffer.copyFrom (0, start, work, 0, 0, n);
            buffer.copyFrom (1, start, work, 1, 0, n);
        }
        else
        {
            buffer.copyFrom (0, start, work, 0, 0, n);
            buffer.addFrom (0, start, work, 1, 0, n);
            buffer.applyGain (0, start, n, 0.5f);
        }
    }

    for (int c = 0; c < 2; ++c)
    {
        inMeter.peak[c].store (std::max (inMeter.peak[c].load(), inPk[c]));
        outMeter.peak[c].store (std::max (outMeter.peak[c].load(), outPk[c]));
        inMeter.rms[c].store ((float) std::sqrt (inSq[c] / total));
        outMeter.rms[c].store ((float) std::sqrt (outSq[c] / total));
    }
    const double den = std::sqrt (cLL * cRR);
    if (den > 1.0e-10)
        correlation.store (correlation.load() * 0.7f + 0.3f * (float) (cLR / den));
}

//==============================================================================
float MateoAudioProcessor::value (const juce::String& id) const
{
    if (auto* p = apvts.getRawParameterValue (id)) return p->load();
    return 0.0f;
}

void MateoAudioProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

void MateoAudioProcessor::resetModule (int module)
{
    const juce::String prefix (moduleInfo (module).prefix);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID().startsWith (prefix))
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->getDefaultValue());
                rp->endChangeGesture();
            }
    modulePresetIdx[module] = -1;
}

void MateoAudioProcessor::applyModulePreset (int module, int index)
{
    const auto& list = modulePresets (module);
    if (index < 0 || index >= (int) list.size()) return;
    resetModule (module);
    for (auto& v : list[(size_t) index].values) setParam (v.id, v.value);
    setParam (moduleInfo (module).onParam, 1.0f);
    modulePresetIdx[module] = index;
}

void MateoAudioProcessor::resetAll()
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }
    for (auto& i : modulePresetIdx) i = -1;
    globalPresetIdx = -1;
}

void MateoAudioProcessor::applyGlobalPreset (int index)
{
    const auto& list = globalPresets();
    if (index < 0 || index >= (int) list.size()) return;
    resetAll();
    for (auto& v : list[(size_t) index].values) setParam (v.id, v.value);
    globalPresetIdx = index;
}

juce::File MateoAudioProcessor::getUserPresetFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Mateo Studio Chain").getChildFile ("Presets");
}

juce::StringArray MateoAudioProcessor::getUserPresetNames() const
{
    juce::StringArray names;
    for (auto& f : getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.mateopreset"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool MateoAudioProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return false;

    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return false;
    if (! xml->writeTo (folder.getChildFile (name + ".mateopreset"))) return false;

    globalPresetIdx = (int) globalPresets().size() + getUserPresetNames().indexOf (name);
    return true;
}

bool MateoAudioProcessor::loadUserPreset (int userIndex)
{
    const auto names = getUserPresetNames();
    if (userIndex < 0 || userIndex >= names.size()) return false;
    auto xml = juce::XmlDocument::parse (getUserPresetFolder().getChildFile (names[userIndex] + ".mateopreset"));
    if (xml == nullptr) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (apvts.state.getType())) return false;
    apvts.replaceState (tree);
    for (auto& i : modulePresetIdx) i = -1;
    globalPresetIdx = (int) globalPresets().size() + userIndex;
    return true;
}

void MateoAudioProcessor::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abStore[abSlot] = apvts.copyState();
    if (abStore[slot].isValid())
        apvts.replaceState (abStore[slot].createCopy());
    abSlot = slot;
}

bool MateoAudioProcessor::matchLoudness()
{
    const float integrated = loudness.integrated.load();
    if (integrated < -60.0f) return false;

    const float target = targetLufs ((int) rv ("lim_target"));
    const float delta = target - integrated;
    const float drive = rb ("lim_on") ? rv ("lim_drive") : 0.0f;
    const float newDrive = juce::jlimit (0.0f, 24.0f, drive + delta);
    const float remaining = delta - (newDrive - drive);

    setParam ("lim_on", 1.0f);
    setParam ("lim_drive", newDrive);
    if (remaining < -0.05f)
        setParam ("out_gain", juce::jlimit (-24.0f, 24.0f, rv ("out_gain") + remaining));

    loudness.resetRequest.store (true);
    return true;
}

//==============================================================================
void MateoAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("MATEO_STATE");
    root.addChild (apvts.copyState(), -1, nullptr);

    juce::ValueTree ui ("UI");
    ui.setProperty ("scale", uiScale, nullptr);
    ui.setProperty ("module", selectedModule, nullptr);
    ui.setProperty ("eqGraph", eqGraphView, nullptr);
    ui.setProperty ("bars", analyzerBars, nullptr);
    root.addChild (ui, -1, nullptr);

    juce::ValueTree ab ("AB");
    ab.setProperty ("slot", abSlot, nullptr);
    for (int s = 0; s < 2; ++s)
    {
        const juce::ValueTree state = (s == abSlot) ? apvts.copyState() : abStore[s];
        if (! state.isValid()) continue;
        juce::ValueTree slotTree ("SLOT");
        slotTree.setProperty ("index", s, nullptr);
        slotTree.addChild (state.createCopy(), -1, nullptr);
        ab.addChild (slotTree, -1, nullptr);
    }
    root.addChild (ab, -1, nullptr);

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void MateoAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);

    if (root.hasType (apvts.state.getType())) // plain parameter state
    {
        apvts.replaceState (root);
        return;
    }
    if (! root.hasType ("MATEO_STATE")) return;

    auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid()) apvts.replaceState (params);

    auto ui = root.getChildWithName ("UI");
    if (ui.isValid())
    {
        uiScale = juce::jlimit (0.6f, 2.0f, (float) ui.getProperty ("scale", 1.0f));
        selectedModule = juce::jlimit (0, numModules - 1, (int) ui.getProperty ("module", 0));
        eqGraphView = (bool) ui.getProperty ("eqGraph", true);
        analyzerBars = (bool) ui.getProperty ("bars", false);
    }

    auto ab = root.getChildWithName ("AB");
    if (ab.isValid())
    {
        abSlot = juce::jlimit (0, 1, (int) ab.getProperty ("slot", 0));
        abStore[0] = abStore[1] = {};
        for (auto slotTree : ab)
        {
            const int idx = juce::jlimit (0, 1, (int) slotTree.getProperty ("index", 0));
            if (slotTree.getNumChildren() > 0) abStore[idx] = slotTree.getChild (0).createCopy();
        }
    }
}

juce::AudioProcessorEditor* MateoAudioProcessor::createEditor()
{
    return new MateoAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MateoAudioProcessor();
}
