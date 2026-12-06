#include "PluginEditor.h"
#include <map>

AyushFXEditor::AyushFXEditor(AyushFXProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    audioProcessor.scanSystemVst3Plugins();

    for (int i = 0; i < 8; ++i)
    {
        auto& s = macroSliders[static_cast<size_t>(i)];
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff9aa0a6));
        s.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff1e2022));
        s.setColour(juce::Slider::thumbColourId, juce::Colours::white);
        addAndMakeVisible(s);

        macroAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, "macro_" + juce::String(i + 1), s);
    }

    setSize(1240, 760);
    setResizable(true, true);
    setResizeLimits(960, 620, 2560, 1440);
    startTimerHz(30);
}

AyushFXEditor::~AyushFXEditor()
{
    stopTimer();
}

void AyushFXEditor::timerCallback()
{
    repaint();
}

void AyushFXEditor::resized()
{
    auto b = getLocalBounds();
    topBarBounds = b.removeFromTop(38);
    bottomBarBounds = b.removeFromBottom(54);
    sidebarBounds = b.removeFromLeft(252);
    canvasBounds = b;

    const int knobSize = 36;
    const int startX = sidebarBounds.getRight() + 26;
    const int spacing = 64;
    const int knobY = bottomBarBounds.getY() + (bottomBarBounds.getHeight() - knobSize) / 2;
    for (int i = 0; i < 8; ++i)
    {
        macroSliders[static_cast<size_t>(i)].setBounds(startX + i * spacing, knobY, knobSize, knobSize);
    }
}

void AyushFXEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1f1f1f));
    drawTopTransportBar(g, topBarBounds);
    drawLeftSidebar(g, sidebarBounds);
    drawGraphCanvas(g, canvasBounds);
    drawBottomMacroBar(g, bottomBarBounds);
}

void AyushFXEditor::drawTopTransportBar(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(juce::Colour(0xff2b2b2b));
    g.fillRect(area);
    g.setColour(juce::Colour(0xff141414));
    g.drawLine(0.0f, static_cast<float>(area.getBottom()), static_cast<float>(area.getRight()), static_cast<float>(area.getBottom()), 1.0f);

    g.setColour(juce::Colours::white.withAlpha(0.92f));
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText("Ayush -FX  |  16-Ch Modular VST3 Host", area.reduced(12, 0), juce::Justification::centredLeft);

    auto rightBadge = area.removeFromRight(360).reduced(8, 7);
    g.setColour(juce::Colour(0xff1b1b1b));
    g.fillRoundedRectangle(rightBadge.toFloat(), 3.0f);
    g.setColour(juce::Colour(0xff67e667));
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText("In: " + juce::String(audioProcessor.graphAudioInsCount)
               + " Ch   |   Out: " + juce::String(audioProcessor.graphAudioOutsCount)
               + " Ch   |   Cables: " + juce::String(static_cast<int>(audioProcessor.cables.size())),
               rightBadge, juce::Justification::centred);
}

void AyushFXEditor::drawLeftSidebar(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(juce::Colour(0xff2c2c2c));
    g.fillRect(area);
    g.setColour(juce::Colour(0xff141414));
    g.drawLine(static_cast<float>(area.getRight()), static_cast<float>(area.getY()),
               static_cast<float>(area.getRight()), static_cast<float>(area.getBottom()), 1.0f);

    auto r = area.reduced(8, 6);

    auto sec1 = r.removeFromTop(24);
    g.setColour(juce::Colour(0xff232323));
    g.fillRect(sec1);
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText("SESSION", sec1.reduced(6, 0), juce::Justification::centredLeft);

    r.removeFromTop(4);
    auto sec2 = r.removeFromTop(24);
    g.setColour(juce::Colour(0xff232323));
    g.fillRect(sec2);
    g.drawText("GRAPH", sec2.reduced(6, 0), juce::Justification::centredLeft);

    r.removeFromTop(8);
    auto drawRow = [&](const juce::String& label, const juce::String& val, bool greenBar = false)
    {
        auto row = r.removeFromTop(26);
        g.setColour(juce::Colour(0xffb5b5b5));
        g.setFont(juce::Font(11.5f));
        g.drawText(label, row.removeFromLeft(105), juce::Justification::centredLeft);

        g.setColour(greenBar ? juce::Colour(0xff77c847) : juce::Colour(0xff1a1a1a));
        g.fillRoundedRectangle(row.reduced(0, 2).toFloat(), 2.0f);
        g.setColour(greenBar ? juce::Colours::black : juce::Colours::white.withAlpha(0.9f));
        g.setFont(juce::Font(11.5f, greenBar ? juce::Font::bold : juce::Font::plain));
        g.drawText(val, row.reduced(6, 0), greenBar ? juce::Justification::centred : juce::Justification::centredLeft);
        r.removeFromTop(3);
    };

    drawRow("Name", audioProcessor.graphName);
    drawRow("Rendering Mode", "Direct VST3 Graph");
    drawRow("MIDI Channel", "Omni", true);

    r.removeFromTop(6);

    {
        auto row = r.removeFromTop(28);
        g.setColour(juce::Colour(0xffb5b5b5));
        g.setFont(juce::Font(11.5f));
        g.drawText("Audio Ins", row.removeFromLeft(105), juce::Justification::centredLeft);

        auto plusR = row.removeFromRight(28).reduced(1, 2);
        auto minusR = row.removeFromRight(28).reduced(1, 2);
        audioInPlusBtn = plusR;
        audioInMinusBtn = minusR;

        g.setColour(juce::Colour(0xff1a1a1a));
        g.fillRoundedRectangle(row.reduced(0, 2).toFloat(), 2.0f);
        g.setColour(juce::Colours::white);
        g.drawText(juce::String(audioProcessor.graphAudioInsCount), row, juce::Justification::centred);

        g.setColour(juce::Colour(0xff424242));
        g.fillRoundedRectangle(minusR.toFloat(), 2.0f);
        g.fillRoundedRectangle(plusR.toFloat(), 2.0f);
        g.setColour(juce::Colours::white);
        g.drawText("-", minusR, juce::Justification::centred);
        g.drawText("+", plusR, juce::Justification::centred);
        r.removeFromTop(4);
    }

    {
        auto row = r.removeFromTop(28);
        g.setColour(juce::Colour(0xffb5b5b5));
        g.setFont(juce::Font(11.5f));
        g.drawText("Audio Outs", row.removeFromLeft(105), juce::Justification::centredLeft);

        auto plusR = row.removeFromRight(28).reduced(1, 2);
        auto minusR = row.removeFromRight(28).reduced(1, 2);
        audioOutPlusBtn = plusR;
        audioOutMinusBtn = minusR;

        g.setColour(juce::Colour(0xff1a1a1a));
        g.fillRoundedRectangle(row.reduced(0, 2).toFloat(), 2.0f);
        g.setColour(juce::Colour(0xff67e667));
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText(juce::String(audioProcessor.graphAudioOutsCount), row, juce::Justification::centred);

        g.setColour(juce::Colour(0xff424242));
        g.fillRoundedRectangle(minusR.toFloat(), 2.0f);
        g.fillRoundedRectangle(plusR.toFloat(), 2.0f);
        g.setColour(juce::Colours::white);
        g.drawText("-", minusR, juce::Justification::centred);
        g.drawText("+", plusR, juce::Justification::centred);
        r.removeFromTop(8);
    }

    {
        auto btnRow = r.removeFromTop(28);
        clearCablesBtn = btnRow.removeFromLeft(btnRow.getWidth() / 2 - 2);
        autoRouteBtn = btnRow.removeFromRight(btnRow.getWidth() - 4);

        g.setColour(juce::Colour(0xff3d3d3d));
        g.fillRoundedRectangle(clearCablesBtn.toFloat(), 3.0f);
        g.fillRoundedRectangle(autoRouteBtn.toFloat(), 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText("Clear Cables", clearCablesBtn, juce::Justification::centred);
        g.drawText("Auto Route", autoRouteBtn, juce::Justification::centred);
    }

    r.removeFromTop(14);
    auto secOut = r.removeFromTop(24);
    g.setColour(juce::Colour(0xff232323));
    g.fillRect(secOut);
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText("OUTPUT CHANNELS (1-16)", secOut.reduced(6, 0), juce::Justification::centredLeft);

    r.removeFromTop(6);
    const int activeOuts = audioProcessor.graphAudioOutsCount;
    for (int ch = 0; ch < AyushFXProcessor::kRealChannels; ++ch)
    {
        auto mRow = r.removeFromTop(16);
        const bool enabled = (ch < activeOuts);
        const float peak = audioProcessor.getOutputPeak(ch);

        g.setColour(enabled ? juce::Colour(0xff67e667) : juce::Colour(0xff666666));
        g.setFont(juce::Font(10.5f, enabled ? juce::Font::bold : juce::Font::plain));
        g.drawText("Out " + juce::String(ch + 1), mRow.removeFromLeft(46), juce::Justification::centredLeft);

        auto bar = mRow.reduced(2, 3).toFloat();
        g.setColour(juce::Colour(0xff161616));
        g.fillRoundedRectangle(bar, 2.0f);
        if (enabled)
        {
            g.setColour(juce::Colour(0xff343a34));
            g.fillRoundedRectangle(bar, 2.0f);
            const float w = bar.getWidth() * juce::jlimit(0.0f, 1.0f, peak);
            if (w > 0.5f)
            {
                g.setColour(juce::Colour(0xff67e667));
                g.fillRoundedRectangle(bar.withWidth(w), 2.0f);
            }
        }
    }
}

juce::Rectangle<float> AyushFXEditor::getNodeBounds(const AyushFXProcessor::GraphNode& node) const
{
    int maxPins = juce::jmax(node.numAudioIns, node.numAudioOuts);
    if (node.type == AyushFXProcessor::NodeType::MidiIn || node.type == AyushFXProcessor::NodeType::MidiOut)
        maxPins = 1;

    const float w = juce::jmax(118.0f, 24.0f + static_cast<float>(maxPins) * 14.0f);
    const float h = (node.type == AyushFXProcessor::NodeType::HostedVst3) ? 62.0f : 52.0f;

    const float cx = static_cast<float>(canvasBounds.getX()) + node.posX * static_cast<float>(canvasBounds.getWidth());
    const float cy = static_cast<float>(canvasBounds.getY()) + node.posY * static_cast<float>(canvasBounds.getHeight());
    return { cx - w * 0.5f, cy - h * 0.5f, w, h };
}

juce::Point<float> AyushFXEditor::getAudioPinCenter(const AyushFXProcessor::GraphNode& node, int pinIndex, bool isOutput) const
{
    const auto nb = getNodeBounds(node);
    const float x = nb.getX() + 14.0f + static_cast<float>(pinIndex) * 14.0f;
    const float y = isOutput ? nb.getBottom() : nb.getY();
    return { x, y };
}

juce::Point<float> AyushFXEditor::getMidiPinCenter(const AyushFXProcessor::GraphNode& node, bool isOutput) const
{
    const auto nb = getNodeBounds(node);
    if (node.type == AyushFXProcessor::NodeType::MidiIn)
        return { nb.getX() + 14.0f, nb.getBottom() };
    if (node.type == AyushFXProcessor::NodeType::MidiOut)
        return { nb.getX() + 14.0f, nb.getY() };

    const float x = nb.getX() + 14.0f + static_cast<float>(isOutput ? node.numAudioOuts : node.numAudioIns) * 14.0f;
    const float y = isOutput ? nb.getBottom() : nb.getY();
    return { x, y };
}

juce::Rectangle<float> AyushFXEditor::getGearBtnBounds(juce::Rectangle<float> nb) const
{
    return { nb.getX() + 8.0f, nb.getBottom() - 22.0f, 16.0f, 15.0f };
}

juce::Rectangle<float> AyushFXEditor::getMuteBtnBounds(juce::Rectangle<float> nb) const
{
    return { nb.getX() + 26.0f, nb.getBottom() - 22.0f, 16.0f, 15.0f };
}

juce::Rectangle<float> AyushFXEditor::getPowerBtnBounds(juce::Rectangle<float> nb) const
{
    return { nb.getX() + 44.0f, nb.getBottom() - 22.0f, 16.0f, 15.0f };
}

void AyushFXEditor::drawGraphCanvas(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(juce::Colour(0xff232323));
    g.fillRect(area);

    auto tabBar = area.removeFromTop(24);
    g.setColour(juce::Colour(0xff2b2b2b));
    g.fillRect(tabBar);
    g.setColour(juce::Colours::white.withAlpha(0.85f));
    g.setFont(juce::Font(11.5f));
    g.drawText(audioProcessor.graphName + "   (Right-click canvas to add VST3  |  Drag green/orange pins to connect cables  |  Double-click VST3 to open UI)",
               tabBar.reduced(10, 0), juce::Justification::centredLeft);

    const juce::ScopedLock sl(audioProcessor.graphLock);

    for (const auto& c : audioProcessor.cables)
    {
        std::shared_ptr<AyushFXProcessor::GraphNode> srcN, dstN;
        for (const auto& n : audioProcessor.nodes)
        {
            if (n == nullptr) continue;
            if (n->id == c.srcNodeId) srcN = n;
            if (n->id == c.dstNodeId) dstN = n;
        }
        if (srcN == nullptr || dstN == nullptr) continue;

        const auto p1 = c.isMidi ? getMidiPinCenter(*srcN, true) : getAudioPinCenter(*srcN, c.srcPin, true);
        const auto p2 = c.isMidi ? getMidiPinCenter(*dstN, false) : getAudioPinCenter(*dstN, c.dstPin, false);

        juce::Path cablePath;
        cablePath.startNewSubPath(p1);
        const float dy = juce::jmax(30.0f, std::abs(p2.y - p1.y) * 0.45f);
        cablePath.cubicTo(p1.x, p1.y + dy, p2.x, p2.y - dy, p2.x, p2.y);

        g.setColour(c.isMidi ? juce::Colour(0xffff9f1c) : juce::Colour(0xff67e667));
        g.strokePath(cablePath, juce::PathStrokeType(2.2f));
    }

    if (isPatchingCable)
    {
        std::shared_ptr<AyushFXProcessor::GraphNode> srcN;
        for (const auto& n : audioProcessor.nodes)
            if (n != nullptr && n->id == patchSrcNodeId) { srcN = n; break; }

        if (srcN != nullptr)
        {
            const auto p1 = patchSrcIsMidi
                ? getMidiPinCenter(*srcN, patchSrcIsOutput)
                : getAudioPinCenter(*srcN, patchSrcPin, patchSrcIsOutput);
            const auto p2 = patchDragCurrentPos;

            juce::Path dragPath;
            dragPath.startNewSubPath(p1);
            const float dy = juce::jmax(30.0f, std::abs(p2.y - p1.y) * 0.45f);
            dragPath.cubicTo(p1.x, p1.y + (patchSrcIsOutput ? dy : -dy),
                             p2.x, p2.y + (patchSrcIsOutput ? -dy : dy),
                             p2.x, p2.y);

            g.setColour(patchSrcIsMidi ? juce::Colour(0xffffb74d) : juce::Colour(0xff9dff9d));
            g.strokePath(dragPath, juce::PathStrokeType(2.4f));
        }
    }

    for (const auto& n : audioProcessor.nodes)
    {
        if (n == nullptr) continue;
        const auto nb = getNodeBounds(*n);

        g.setColour(juce::Colours::black.withAlpha(0.35f));
        g.fillRoundedRectangle(nb.translated(2.0f, 3.0f), 4.0f);

        const bool isVst = (n->type == AyushFXProcessor::NodeType::HostedVst3);
        g.setColour(isVst ? juce::Colour(0xffa9a9a9) : juce::Colour(0xff8e8e8e));
        g.fillRoundedRectangle(nb, 4.0f);
        g.setColour(juce::Colour(0xff4a4a4a));
        g.drawRoundedRectangle(nb, 4.0f, 1.0f);

        g.setColour(juce::Colour(0xff141414));
        g.setFont(juce::Font(12.5f, juce::Font::bold));
        auto titleArea = nb.reduced(8.0f, 6.0f);
        if (isVst)
            titleArea.removeFromBottom(16.0f);
        g.drawText(n->name, titleArea, isVst ? juce::Justification::centredLeft : juce::Justification::centred);

        if (isVst)
        {
            const auto gearR = getGearBtnBounds(nb);
            const auto muteR = getMuteBtnBounds(nb);
            const auto pwrR  = getPowerBtnBounds(nb);

            g.setColour(juce::Colour(0xff6e6e6e));
            g.fillRoundedRectangle(gearR, 2.0f);
            g.setColour(juce::Colour(0xff141414));
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText("*", gearR, juce::Justification::centred);

            g.setColour(n->muted ? juce::Colour(0xffe53935) : juce::Colour(0xff6e6e6e));
            g.fillRoundedRectangle(muteR, 2.0f);
            g.setColour(n->muted ? juce::Colours::white : juce::Colour(0xff141414));
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("M", muteR, juce::Justification::centred);

            g.setColour(!n->bypassed ? juce::Colour(0xff1e88e5) : juce::Colour(0xff6e6e6e));
            g.fillRoundedRectangle(pwrR, 2.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("I", pwrR, juce::Justification::centred);
        }

        for (int p = 0; p < n->numAudioIns; ++p)
        {
            const auto pc = getAudioPinCenter(*n, p, false);
            const juce::Rectangle<float> pinBox(pc.x - 4.0f, pc.y - 4.0f, 8.0f, 8.0f);
            g.setColour(juce::Colour(0xff67e667));
            g.fillRoundedRectangle(pinBox, 1.5f);
            g.setColour(juce::Colour(0xff1b3d1b));
            g.drawRoundedRectangle(pinBox, 1.5f, 1.0f);
        }

        for (int p = 0; p < n->numAudioOuts; ++p)
        {
            const auto pc = getAudioPinCenter(*n, p, true);
            const juce::Rectangle<float> pinBox(pc.x - 4.0f, pc.y - 4.0f, 8.0f, 8.0f);
            g.setColour(juce::Colour(0xff67e667));
            g.fillRoundedRectangle(pinBox, 1.5f);
            g.setColour(juce::Colour(0xff1b3d1b));
            g.drawRoundedRectangle(pinBox, 1.5f, 1.0f);
        }

        if (n->hasMidiIn)
        {
            const auto mc = getMidiPinCenter(*n, false);
            const juce::Rectangle<float> mBox(mc.x - 4.0f, mc.y - 4.0f, 8.0f, 8.0f);
            g.setColour(juce::Colour(0xffff9f1c));
            g.fillRoundedRectangle(mBox, 1.5f);
        }
        if (n->hasMidiOut)
        {
            const auto mc = getMidiPinCenter(*n, true);
            const juce::Rectangle<float> mBox(mc.x - 4.0f, mc.y - 4.0f, 8.0f, 8.0f);
            g.setColour(juce::Colour(0xffff9f1c));
            g.fillRoundedRectangle(mBox, 1.5f);
        }
    }
}

void AyushFXEditor::drawBottomMacroBar(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(juce::Colour(0xff2c2c2c));
    g.fillRect(area);
    g.setColour(juce::Colour(0xff141414));
    g.drawLine(0.0f, static_cast<float>(area.getY()), static_cast<float>(area.getRight()), static_cast<float>(area.getY()), 1.0f);
}

void AyushFXEditor::openGraphContextMenu(juce::Point<int> screenPos)
{
    juce::PopupMenu menu;
    menu.addSectionHeader("Graph I/O");

    juce::PopupMenu::Item itemAIn("Audio Inputs");
    itemAIn.setTicked(audioProcessor.audioInputsEnabled);
    itemAIn.action = [this] { audioProcessor.audioInputsEnabled = !audioProcessor.audioInputsEnabled; repaint(); };
    menu.addItem(itemAIn);

    juce::PopupMenu::Item itemAOut("Audio Outputs");
    itemAOut.setTicked(audioProcessor.audioOutputsEnabled);
    itemAOut.action = [this] { audioProcessor.audioOutputsEnabled = !audioProcessor.audioOutputsEnabled; repaint(); };
    menu.addItem(itemAOut);

    juce::PopupMenu::Item itemMIn("MIDI Input");
    itemMIn.setTicked(audioProcessor.midiInputEnabled);
    itemMIn.action = [this] { audioProcessor.midiInputEnabled = !audioProcessor.midiInputEnabled; repaint(); };
    menu.addItem(itemMIn);

    juce::PopupMenu::Item itemMOut("MIDI Output");
    itemMOut.setTicked(audioProcessor.midiOutputEnabled);
    itemMOut.action = [this] { audioProcessor.midiOutputEnabled = !audioProcessor.midiOutputEnabled; repaint(); };
    menu.addItem(itemMOut);

    menu.addSeparator();
    menu.addItem("Auto-Route Connected Plugins", [this] { audioProcessor.autoRouteGraph(); repaint(); });
    menu.addItem("Clear All Cables", [this] { audioProcessor.clearAllCables(); repaint(); });
    menu.addItem("Gather Nodes", [this] { audioProcessor.gatherNodesLayout(); repaint(); });
    menu.addItem("Configure VST3 Paths...", [this] { openVst3PathManagerDialog(); });

    menu.addSeparator();
    menu.addSectionHeader("Plugins (Default 2-In / 2-Out)");

    menu.addItem("Load .vst3 File from Disk...", [this]
    {
        const auto defaultDir = audioProcessor.getVst3SearchPaths().size() > 0
            ? juce::File(audioProcessor.getVst3SearchPaths()[0])
            : juce::File("C:\\Program Files\\Common Files\\VST3");

        fileChooser = std::make_unique<juce::FileChooser>("Select VST3 Plugin", defaultDir, "*.vst3");
        auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        fileChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (!f.exists()) return;
            juce::String err;
            if (!audioProcessor.addVst3FileToGraph(f, 0.42f, 0.43f, err))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "VST3 Load Error", err);
            repaint();
        });
    });

    const auto& scanned = audioProcessor.getScannedVst3List();
    if (!scanned.isEmpty())
    {
        std::map<juce::String, juce::PopupMenu> byVendor;
        for (int i = 0; i < scanned.size(); ++i)
        {
            const auto* d = scanned.getUnchecked(i);
            if (d == nullptr) continue;
            const juce::String vName = d->manufacturerName.isNotEmpty() ? d->manufacturerName : "VST3";
            const juce::PluginDescription descCopy = *d;
            byVendor[vName].addItem(d->name, [this, descCopy]
            {
                juce::String err;
                if (!audioProcessor.addVst3NodeToGraph(descCopy, 0.42f, 0.43f, err))
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "VST3 Load Error", err);
                repaint();
            });
        }

        for (auto& kv : byVendor)
            menu.addSubMenu(kv.first, kv.second);
    }

    menu.showMenuAsync(juce::PopupMenu::Options()
        .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 2, 2)));
}

void AyushFXEditor::openNodeSettingsMenu(int nodeId, juce::Point<int> screenPos)
{
    juce::PopupMenu menu;
    menu.addSectionHeader("Channel Configuration (Mono -> 9.1.6)");

    using Mode = AyushFXProcessor::ChannelLayoutMode;
    const Mode modes[] = {
        Mode::Mono, Mode::Stereo, Mode::Quad,
        Mode::Surround51, Mode::Surround71, Mode::Surround714, Mode::Surround916
    };

    Mode curMode = Mode::Stereo;
    {
        const juce::ScopedLock sl(audioProcessor.graphLock);
        for (const auto& n : audioProcessor.nodes)
            if (n != nullptr && n->id == nodeId) { curMode = n->layoutMode; break; }
    }

    for (Mode m : modes)
    {
        juce::PopupMenu::Item item(AyushFXProcessor::layoutToName(m));
        item.setTicked(m == curMode);
        item.action = [this, nodeId, m]
        {
            audioProcessor.setNodeChannelLayout(nodeId, m);
            repaint();
        };
        menu.addItem(item);
    }

    menu.addSeparator();
    menu.addItem("Open Plugin Editor UI", [this, nodeId]
    {
        audioProcessor.openVst3EditorWindow(nodeId);
    });
    menu.addItem("Remove Plugin", [this, nodeId]
    {
        audioProcessor.removeNode(nodeId);
        repaint();
    });

    menu.showMenuAsync(juce::PopupMenu::Options()
        .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 2, 2)));
}

void AyushFXEditor::openVst3PathManagerDialog()
{
    auto* aw = new juce::AlertWindow("VST3 Search Folders",
                                     "Add folder path containing .vst3 plugins (e.g. dearVR PRO 2):",
                                     juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor("pathInput", "C:\\Program Files\\Common Files\\VST3", "Folder Path:");
    aw->addButton("Add & Rescan", 1);
    aw->addButton("Cancel", 0);

    aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw](int res)
    {
        if (res == 1)
        {
            audioProcessor.addCustomVst3Path(aw->getTextEditorContents("pathInput"));
            audioProcessor.scanSystemVst3Plugins();
            repaint();
        }
        delete aw;
    }), false);
}

void AyushFXEditor::mouseDown(const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();

    if (audioInMinusBtn.contains(pos))
    {
        audioProcessor.setGraphAudioInCount(audioProcessor.graphAudioInsCount - 1);
        repaint();
        return;
    }
    if (audioInPlusBtn.contains(pos))
    {
        audioProcessor.setGraphAudioInCount(audioProcessor.graphAudioInsCount + 1);
        repaint();
        return;
    }
    if (audioOutMinusBtn.contains(pos))
    {
        audioProcessor.setGraphAudioOutCount(audioProcessor.graphAudioOutsCount - 1);
        repaint();
        return;
    }
    if (audioOutPlusBtn.contains(pos))
    {
        audioProcessor.setGraphAudioOutCount(audioProcessor.graphAudioOutsCount + 1);
        repaint();
        return;
    }
    if (clearCablesBtn.contains(pos))
    {
        audioProcessor.clearAllCables();
        repaint();
        return;
    }
    if (autoRouteBtn.contains(pos))
    {
        audioProcessor.autoRouteGraph();
        repaint();
        return;
    }

    if (!canvasBounds.contains(pos))
        return;

    const auto fpos = e.position;

    {
        const juce::ScopedLock sl(audioProcessor.graphLock);
        for (auto it = audioProcessor.nodes.rbegin(); it != audioProcessor.nodes.rend(); ++it)
        {
            if (*it == nullptr) continue;
            const auto& node = **it;

            for (int p = 0; p < node.numAudioOuts; ++p)
            {
                if (getAudioPinCenter(node, p, true).getDistanceFrom(fpos) <= 9.0f)
                {
                    if (e.mods.isRightButtonDown())
                        return;
                    isPatchingCable = true;
                    patchSrcNodeId = node.id;
                    patchSrcPin = p;
                    patchSrcIsOutput = true;
                    patchSrcIsMidi = false;
                    patchDragCurrentPos = fpos;
                    repaint();
                    return;
                }
            }

            for (int p = 0; p < node.numAudioIns; ++p)
            {
                if (getAudioPinCenter(node, p, false).getDistanceFrom(fpos) <= 9.0f)
                {
                    if (e.mods.isRightButtonDown())
                    {
                        audioProcessor.disconnectDstPin(node.id, p, false);
                        repaint();
                        return;
                    }
                    isPatchingCable = true;
                    patchSrcNodeId = node.id;
                    patchSrcPin = p;
                    patchSrcIsOutput = false;
                    patchSrcIsMidi = false;
                    patchDragCurrentPos = fpos;
                    repaint();
                    return;
                }
            }

            if (node.hasMidiOut && getMidiPinCenter(node, true).getDistanceFrom(fpos) <= 9.0f)
            {
                isPatchingCable = true;
                patchSrcNodeId = node.id;
                patchSrcPin = 0;
                patchSrcIsOutput = true;
                patchSrcIsMidi = true;
                patchDragCurrentPos = fpos;
                repaint();
                return;
            }
            if (node.hasMidiIn && getMidiPinCenter(node, false).getDistanceFrom(fpos) <= 9.0f)
            {
                if (e.mods.isRightButtonDown())
                {
                    audioProcessor.disconnectDstPin(node.id, 0, true);
                    repaint();
                    return;
                }
                isPatchingCable = true;
                patchSrcNodeId = node.id;
                patchSrcPin = 0;
                patchSrcIsOutput = false;
                patchSrcIsMidi = true;
                patchDragCurrentPos = fpos;
                repaint();
                return;
            }
        }
    }

    if (e.mods.isRightButtonDown())
    {
        openGraphContextMenu(localPointToGlobal(pos));
        return;
    }

    int gearTargetId = -1;
    juce::Point<int> gearScreenPos;

    {
        const juce::ScopedLock sl(audioProcessor.graphLock);
        for (auto it = audioProcessor.nodes.rbegin(); it != audioProcessor.nodes.rend(); ++it)
        {
            if (*it == nullptr) continue;
            const auto nb = getNodeBounds(**it);

            if ((*it)->type == AyushFXProcessor::NodeType::HostedVst3)
            {
                if (getGearBtnBounds(nb).contains(fpos))
                {
                    gearTargetId = (*it)->id;
                    gearScreenPos = localPointToGlobal(pos);
                    break;
                }
                if (getMuteBtnBounds(nb).contains(fpos))
                {
                    (*it)->muted = !(*it)->muted;
                    repaint();
                    return;
                }
                if (getPowerBtnBounds(nb).contains(fpos))
                {
                    (*it)->bypassed = !(*it)->bypassed;
                    repaint();
                    return;
                }
            }

            if (nb.contains(fpos))
            {
                draggedNodeId = (*it)->id;
                dragNodeOffset = fpos - nb.getCentre();
                return;
            }
        }
    }

    if (gearTargetId >= 0)
    {
        openNodeSettingsMenu(gearTargetId, gearScreenPos);
    }
}

void AyushFXEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (isPatchingCable)
    {
        patchDragCurrentPos = e.position;
        repaint();
        return;
    }

    if (draggedNodeId < 0 || canvasBounds.getWidth() <= 0 || canvasBounds.getHeight() <= 0)
        return;

    const auto targetCenter = e.position - dragNodeOffset;
    const float nx = juce::jlimit(0.08f, 0.92f,
        (targetCenter.x - static_cast<float>(canvasBounds.getX())) / static_cast<float>(canvasBounds.getWidth()));
    const float ny = juce::jlimit(0.10f, 0.90f,
        (targetCenter.y - static_cast<float>(canvasBounds.getY())) / static_cast<float>(canvasBounds.getHeight()));

    const juce::ScopedLock sl(audioProcessor.graphLock);
    for (auto& n : audioProcessor.nodes)
    {
        if (n != nullptr && n->id == draggedNodeId)
        {
            n->posX = nx;
            n->posY = ny;
            break;
        }
    }
    repaint();
}

void AyushFXEditor::mouseUp(const juce::MouseEvent& e)
{
    if (isPatchingCable)
    {
        const auto dropPos = e.position;
        int targetNodeId = -1;
        int targetPin = -1;
        bool targetIsOutput = false;

        {
            const juce::ScopedLock sl(audioProcessor.graphLock);
            for (const auto& n : audioProcessor.nodes)
            {
                if (n == nullptr || n->id == patchSrcNodeId) continue;

                if (!patchSrcIsMidi)
                {
                    if (patchSrcIsOutput)
                    {
                        for (int p = 0; p < n->numAudioIns; ++p)
                        {
                            if (getAudioPinCenter(*n, p, false).getDistanceFrom(dropPos) <= 12.0f)
                            {
                                targetNodeId = n->id;
                                targetPin = p;
                                targetIsOutput = false;
                                break;
                            }
                        }
                    }
                    else
                    {
                        for (int p = 0; p < n->numAudioOuts; ++p)
                        {
                            if (getAudioPinCenter(*n, p, true).getDistanceFrom(dropPos) <= 12.0f)
                            {
                                targetNodeId = n->id;
                                targetPin = p;
                                targetIsOutput = true;
                                break;
                            }
                        }
                    }
                }
                else
                {
                    if (patchSrcIsOutput && n->hasMidiIn && getMidiPinCenter(*n, false).getDistanceFrom(dropPos) <= 12.0f)
                    {
                        targetNodeId = n->id;
                        targetPin = 0;
                        targetIsOutput = false;
                    }
                    else if (!patchSrcIsOutput && n->hasMidiOut && getMidiPinCenter(*n, true).getDistanceFrom(dropPos) <= 12.0f)
                    {
                        targetNodeId = n->id;
                        targetPin = 0;
                        targetIsOutput = true;
                    }
                }

                if (targetNodeId >= 0) break;
            }
        }

        if (targetNodeId >= 0)
        {
            if (patchSrcIsOutput && !targetIsOutput)
                audioProcessor.connectPins(patchSrcNodeId, patchSrcPin, targetNodeId, targetPin, patchSrcIsMidi);
            else if (!patchSrcIsOutput && targetIsOutput)
                audioProcessor.connectPins(targetNodeId, targetPin, patchSrcNodeId, patchSrcPin, patchSrcIsMidi);
        }

        isPatchingCable = false;
        patchSrcNodeId = -1;
        patchSrcPin = -1;
        repaint();
    }

    draggedNodeId = -1;
}

void AyushFXEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    int targetId = -1;
    {
        const juce::ScopedLock sl(audioProcessor.graphLock);
        for (auto it = audioProcessor.nodes.rbegin(); it != audioProcessor.nodes.rend(); ++it)
        {
            if (*it != nullptr && (*it)->type == AyushFXProcessor::NodeType::HostedVst3
                && getNodeBounds(**it).contains(e.position))
            {
                targetId = (*it)->id;
                break;
            }
        }
    }

    if (targetId >= 0)
        audioProcessor.openVst3EditorWindow(targetId);
}
