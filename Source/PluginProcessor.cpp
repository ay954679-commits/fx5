#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <unordered_map>

namespace
{
struct BusBuilder final : public juce::AudioProcessor
{
    static BusesProperties create16x16()
    {
        BusesProperties props;
        for (int i = 0; i < AyushFXProcessor::kRealChannels; ++i)
        {
            props.addBus(true,
                         "In " + juce::String(i + 1),
                         juce::AudioChannelSet::discreteChannels(1),
                         true);
        }
        for (int i = 0; i < AyushFXProcessor::kRealChannels; ++i)
        {
            props.addBus(false,
                         "Out " + juce::String(i + 1),
                         juce::AudioChannelSet::discreteChannels(1),
                         true);
        }
        return props;
    }

    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    const juce::String getName() const override { return {}; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
};
} // namespace

AyushFXProcessor::AyushFXProcessor()
    : AudioProcessor(BusBuilder::create16x16()),
      apvts(*this, nullptr, "AYUSH_FX_GRAPH_STATE", createParameterLayout())
{
    formatManager.addDefaultFormats();

    for (int c = 0; c < kRealChannels; ++c)
    {
        inputPeaks[static_cast<size_t>(c)].store(0.0f);
        outputPeaks[static_cast<size_t>(c)].store(0.0f);
    }

    customVst3Paths.add("C:\\Program Files\\Common Files\\VST3");
    customVst3Paths.add("C:\\Program Files\\VST3");

    initDefaultGraph();
}

AyushFXProcessor::~AyushFXProcessor()
{
    const juce::ScopedLock sl(graphLock);
    for (auto& n : nodes)
    {
        if (n != nullptr)
        {
            n->vst3Window.reset();
            n->vst3Editor.reset();
            if (n->vst3Instance != nullptr)
                n->vst3Instance->releaseResources();
        }
    }
    nodes.clear();
    cables.clear();
}

int AyushFXProcessor::layoutToChannels(ChannelLayoutMode mode) noexcept
{
    switch (mode)
    {
        case ChannelLayoutMode::Mono:        return 1;
        case ChannelLayoutMode::Stereo:      return 2;
        case ChannelLayoutMode::Quad:        return 4;
        case ChannelLayoutMode::Surround51:  return 6;
        case ChannelLayoutMode::Surround71:  return 8;
        case ChannelLayoutMode::Surround714: return 12;
        case ChannelLayoutMode::Surround916: return 16;
        default:                             return 2;
    }
}

juce::String AyushFXProcessor::layoutToName(ChannelLayoutMode mode)
{
    switch (mode)
    {
        case ChannelLayoutMode::Mono:        return "Mono (1-Ch)";
        case ChannelLayoutMode::Stereo:      return "Stereo (2-Ch)";
        case ChannelLayoutMode::Quad:        return "Quad (4-Ch)";
        case ChannelLayoutMode::Surround51:  return "5.1 (6-Ch)";
        case ChannelLayoutMode::Surround71:  return "7.1 (8-Ch)";
        case ChannelLayoutMode::Surround714: return "7.1.4 (12-Ch)";
        case ChannelLayoutMode::Surround916: return "9.1.6 (16-Ch)";
        default:                             return "Stereo (2-Ch)";
    }
}

void AyushFXProcessor::initDefaultGraph()
{
    const juce::ScopedLock sl(graphLock);
    nodes.clear();
    cables.clear();
    nextNodeId = 1;

    graphAudioInsCount = 2;
    graphAudioOutsCount = 2;

    auto nIn = std::make_shared<GraphNode>();
    nIn->id = nextNodeId++;
    nIn->type = NodeType::AudioIn;
    nIn->name = "Audio In";
    nIn->vendor = "Host Inputs";
    nIn->numAudioIns = 0;
    nIn->numAudioOuts = graphAudioInsCount;
    nIn->hasMidiIn = false;
    nIn->hasMidiOut = false;
    nIn->layoutMode = ChannelLayoutMode::Stereo;
    nIn->posX = 0.30f;
    nIn->posY = 0.22f;

    auto nOut = std::make_shared<GraphNode>();
    nOut->id = nextNodeId++;
    nOut->type = NodeType::AudioOut;
    nOut->name = "Audio Out";
    nOut->vendor = "Host Outputs";
    nOut->numAudioIns = graphAudioOutsCount;
    nOut->numAudioOuts = 0;
    nOut->hasMidiIn = false;
    nOut->hasMidiOut = false;
    nOut->layoutMode = ChannelLayoutMode::Stereo;
    nOut->posX = 0.30f;
    nOut->posY = 0.64f;

    auto nMidiIn = std::make_shared<GraphNode>();
    nMidiIn->id = nextNodeId++;
    nMidiIn->type = NodeType::MidiIn;
    nMidiIn->name = "MIDI In";
    nMidiIn->numAudioIns = 0;
    nMidiIn->numAudioOuts = 0;
    nMidiIn->hasMidiIn = false;
    nMidiIn->hasMidiOut = true;
    nMidiIn->posX = 0.64f;
    nMidiIn->posY = 0.22f;

    auto nMidiOut = std::make_shared<GraphNode>();
    nMidiOut->id = nextNodeId++;
    nMidiOut->type = NodeType::MidiOut;
    nMidiOut->name = "MIDI Out";
    nMidiOut->numAudioIns = 0;
    nMidiOut->numAudioOuts = 0;
    nMidiOut->hasMidiIn = true;
    nMidiOut->hasMidiOut = false;
    nMidiOut->posX = 0.64f;
    nMidiOut->posY = 0.64f;

    nodes.push_back(std::move(nIn));
    nodes.push_back(std::move(nOut));
    nodes.push_back(std::move(nMidiIn));
    nodes.push_back(std::move(nMidiOut));
}

juce::StringArray AyushFXProcessor::getVst3SearchPaths() const
{
    juce::StringArray paths;
    for (int i = 0; i < formatManager.getNumFormats(); ++i)
    {
        auto* fmt = formatManager.getFormat(i);
        if (fmt != nullptr && fmt->getName().containsIgnoreCase("VST3"))
        {
            const auto defSearch = fmt->getDefaultLocationsToSearch();
            for (int j = 0; j < defSearch.getNumPaths(); ++j)
            {
                const auto p = defSearch[j].getFullPathName();
                if (!paths.contains(p))
                    paths.add(p);
            }
        }
    }

    for (const auto& p : customVst3Paths)
    {
        if (p.isNotEmpty() && !paths.contains(p))
            paths.add(p);
    }

    return paths;
}

void AyushFXProcessor::addCustomVst3Path(const juce::String& folderPath)
{
    const auto trimmed = folderPath.trim();
    if (trimmed.isNotEmpty() && !customVst3Paths.contains(trimmed))
        customVst3Paths.add(trimmed);
}

void AyushFXProcessor::scanSystemVst3Plugins()
{
    scannedVst3s.clear();

    const auto allPaths = getVst3SearchPaths();
    juce::FileSearchPath searchPath;
    for (const auto& p : allPaths)
    {
        const juce::File f(p);
        if (f.exists())
            searchPath.add(f);
    }

    for (int i = 0; i < formatManager.getNumFormats(); ++i)
    {
        auto* fmt = formatManager.getFormat(i);
        if (fmt != nullptr && fmt->getName().containsIgnoreCase("VST3"))
        {
            juce::PluginDirectoryScanner scanner(knownPlugins, *fmt, searchPath, true, juce::File());
            juce::String pluginBeingScanned;
            while (scanner.scanNextFile(true, pluginBeingScanned)) {}
        }
    }

    for (const auto& desc : knownPlugins.getTypes())
    {
        if (desc.pluginFormatName.containsIgnoreCase("VST3"))
            scannedVst3s.add(new juce::PluginDescription(desc));
    }
}

void AyushFXProcessor::applyLayoutToHostedInstance(GraphNode& node, int numCh)
{
    const int targetCh = juce::jlimit(1, kRealChannels, numCh);
    node.numAudioIns = targetCh;
    node.numAudioOuts = targetCh;

    if (node.vst3Instance == nullptr)
        return;

    auto layout = node.vst3Instance->getBusesLayout();
    juce::AudioChannelSet targetSet;

    if (targetCh <= 1)
        targetSet = juce::AudioChannelSet::mono();
    else if (targetCh == 2)
        targetSet = juce::AudioChannelSet::stereo();
    else if (targetCh == 4)
        targetSet = juce::AudioChannelSet::quadraphonic();
    else if (targetCh == 6)
        targetSet = juce::AudioChannelSet::create5point1();
    else if (targetCh == 8)
        targetSet = juce::AudioChannelSet::create7point1();
    else if (targetCh == 12)
        targetSet = juce::AudioChannelSet::create7point1point4();
    else
        targetSet = juce::AudioChannelSet::discreteChannels(targetCh);

    for (int b = 0; b < layout.inputBuses.size(); ++b)
        layout.inputBuses.getReference(b) = targetSet;
    for (int b = 0; b < layout.outputBuses.size(); ++b)
        layout.outputBuses.getReference(b) = targetSet;

    if (!node.vst3Instance->setBusesLayout(layout))
    {
        auto fallback = node.vst3Instance->getBusesLayout();
        const auto disc = juce::AudioChannelSet::discreteChannels(targetCh);
        for (int b = 0; b < fallback.inputBuses.size(); ++b)
            fallback.inputBuses.getReference(b) = disc;
        for (int b = 0; b < fallback.outputBuses.size(); ++b)
            fallback.outputBuses.getReference(b) = disc;
        node.vst3Instance->setBusesLayout(fallback);
    }

    node.vst3Instance->prepareToPlay(fs, blockSize);
}

bool AyushFXProcessor::addVst3NodeToGraph(const juce::PluginDescription& desc,
                                          float xNorm, float yNorm, juce::String& errOut)
{
    juce::String errorMessage;
    auto instance = formatManager.createPluginInstance(desc, fs, blockSize, errorMessage);
    if (instance == nullptr)
    {
        errOut = "Failed to load VST3 (" + desc.name + "): " + errorMessage;
        return false;
    }

    const juce::ScopedLock sl(graphLock);
    if (static_cast<int>(nodes.size()) >= kMaxGraphNodes)
    {
        errOut = "Maximum graph nodes reached.";
        return false;
    }

    auto node = std::make_shared<GraphNode>();
    node->id = nextNodeId++;
    node->type = NodeType::HostedVst3;
    node->name = desc.name;
    node->vendor = desc.manufacturerName.isNotEmpty() ? desc.manufacturerName : "VST3";
    node->filePath = desc.fileOrIdentifier;
    node->layoutMode = ChannelLayoutMode::Stereo;
    node->numAudioIns = 2;
    node->numAudioOuts = 2;
    node->hasMidiIn = true;
    node->hasMidiOut = instance->producesMidi();
    node->posX = juce::jlimit(0.12f, 0.88f, xNorm);
    node->posY = juce::jlimit(0.15f, 0.85f, yNorm);
    node->vst3Instance = std::move(instance);

    applyLayoutToHostedInstance(*node, 2);

    nodes.push_back(std::move(node));
    return true;
}

bool AyushFXProcessor::addVst3FileToGraph(const juce::File& vst3File,
                                        float xNorm, float yNorm, juce::String& errOut)
{
    if (!vst3File.exists())
    {
        errOut = "Selected .vst3 file does not exist.";
        return false;
    }

    if (vst3File.getParentDirectory().getFullPathName().isNotEmpty())
        addCustomVst3Path(vst3File.getParentDirectory().getFullPathName());

    juce::OwnedArray<juce::PluginDescription> found;
    for (int i = 0; i < formatManager.getNumFormats(); ++i)
    {
        auto* fmt = formatManager.getFormat(i);
        if (fmt != nullptr && fmt->getName().containsIgnoreCase("VST3"))
            fmt->findAllTypesForFile(found, vst3File.getFullPathName());
    }

    if (found.isEmpty())
    {
        errOut = "No valid VST3 plugin found in file.";
        return false;
    }

    return addVst3NodeToGraph(*found.getFirst(), xNorm, yNorm, errOut);
}

void AyushFXProcessor::setNodeChannelLayout(int nodeId, ChannelLayoutMode mode)
{
    const juce::ScopedLock sl(graphLock);
    const int ch = layoutToChannels(mode);

    for (auto& n : nodes)
    {
        if (n != nullptr && n->id == nodeId)
        {
            n->layoutMode = mode;
            if (n->type == NodeType::AudioIn)
            {
                graphAudioInsCount = ch;
                n->numAudioOuts = ch;
            }
            else if (n->type == NodeType::AudioOut)
            {
                graphAudioOutsCount = ch;
                n->numAudioIns = ch;
            }
            else if (n->type == NodeType::HostedVst3)
            {
                applyLayoutToHostedInstance(*n, ch);
            }
            break;
        }
    }

    cables.erase(std::remove_if(cables.begin(), cables.end(),
                               [this](const PatchCable& c)
                               {
                                   if (c.isMidi) return false;
                                   int maxSrc = 0, maxDst = 0;
                                   for (const auto& n : nodes)
                                   {
                                       if (n == nullptr) continue;
                                       if (n->id == c.srcNodeId) maxSrc = n->numAudioOuts;
                                       if (n->id == c.dstNodeId) maxDst = n->numAudioIns;
                                   }
                                   return c.srcPin >= maxSrc || c.dstPin >= maxDst;
                               }),
                 cables.end());

    updateActiveGraphChannelCountsFromConnections();
}

void AyushFXProcessor::setGraphAudioInCount(int count)
{
    const juce::ScopedLock sl(graphLock);
    graphAudioInsCount = juce::jlimit(1, kRealChannels, count);
    for (auto& n : nodes)
    {
        if (n != nullptr && n->type == NodeType::AudioIn)
        {
            n->numAudioOuts = graphAudioInsCount;
            break;
        }
    }
    cables.erase(std::remove_if(cables.begin(), cables.end(),
                               [this](const PatchCable& c)
                               {
                                   if (c.isMidi) return false;
                                   for (const auto& n : nodes)
                                       if (n != nullptr && n->id == c.srcNodeId && n->type == NodeType::AudioIn)
                                           return c.srcPin >= graphAudioInsCount;
                                   return false;
                               }),
                 cables.end());
    updateActiveGraphChannelCountsFromConnections();
}

void AyushFXProcessor::setGraphAudioOutCount(int count)
{
    const juce::ScopedLock sl(graphLock);
    graphAudioOutsCount = juce::jlimit(1, kRealChannels, count);
    for (auto& n : nodes)
    {
        if (n != nullptr && n->type == NodeType::AudioOut)
        {
            n->numAudioIns = graphAudioOutsCount;
            break;
        }
    }
    cables.erase(std::remove_if(cables.begin(), cables.end(),
                               [this](const PatchCable& c)
                               {
                                   if (c.isMidi) return false;
                                   for (const auto& n : nodes)
                                       if (n != nullptr && n->id == c.dstNodeId && n->type == NodeType::AudioOut)
                                           return c.dstPin >= graphAudioOutsCount;
                                   return false;
                               }),
                 cables.end());
    updateActiveGraphChannelCountsFromConnections();
}

void AyushFXProcessor::removeNode(int nodeId)
{
    const juce::ScopedLock sl(graphLock);
    for (auto it = nodes.begin(); it != nodes.end(); ++it)
    {
        if ((*it) != nullptr && (*it)->id == nodeId)
        {
            if ((*it)->type == NodeType::AudioIn || (*it)->type == NodeType::AudioOut
                || (*it)->type == NodeType::MidiIn || (*it)->type == NodeType::MidiOut)
                return;

            (*it)->vst3Window.reset();
            (*it)->vst3Editor.reset();
            if ((*it)->vst3Instance != nullptr)
                (*it)->vst3Instance->releaseResources();

            nodes.erase(it);
            break;
        }
    }

    cables.erase(std::remove_if(cables.begin(), cables.end(),
                               [nodeId](const PatchCable& c) { return c.srcNodeId == nodeId || c.dstNodeId == nodeId; }),
                 cables.end());

    updateActiveGraphChannelCountsFromConnections();
}

void AyushFXProcessor::openVst3EditorWindow(int nodeId)
{
    const juce::ScopedLock sl(graphLock);
    for (auto& n : nodes)
    {
        if (n != nullptr && n->id == nodeId && n->type == NodeType::HostedVst3 && n->vst3Instance != nullptr)
        {
            if (n->vst3Window != nullptr)
            {
                n->vst3Window->setVisible(true);
                n->vst3Window->toFront(true);
                return;
            }

            auto* ed = n->vst3Instance->createEditorIfNeeded();
            if (ed == nullptr)
                return;

            struct HostedWindow final : public juce::DocumentWindow
            {
                HostedWindow(const juce::String& title, juce::Component* contentComp)
                    : juce::DocumentWindow(title,
                                           juce::Desktop::getInstance().getDefaultLookAndFeel()
                                               .findColour(juce::ResizableWindow::backgroundColourId),
                                           juce::DocumentWindow::closeButton)
                {
                    setUsingNativeTitleBar(true);
                    setContentOwned(contentComp, true);
                    centreWithSize(getWidth(), getHeight());
                    setVisible(true);
                }

                void closeButtonPressed() override
                {
                    setVisible(false);
                }
            };

            n->vst3Editor.reset(ed);
            n->vst3Window = std::make_unique<HostedWindow>(n->name, n->vst3Editor.get());
            return;
        }
    }
}

void AyushFXProcessor::updateActiveGraphChannelCountsFromConnections()
{
    for (const auto& n : nodes)
    {
        if (n == nullptr) continue;
        if (n->type == NodeType::AudioOut)
        {
            int maxPin = n->numAudioIns - 1;
            for (const auto& c : cables)
            {
                if (!c.isMidi && c.dstNodeId == n->id)
                    maxPin = juce::jmax(maxPin, c.dstPin);
            }
            n->numAudioIns = juce::jlimit(1, kRealChannels, maxPin + 1);
            graphAudioOutsCount = n->numAudioIns;
        }
        else if (n->type == NodeType::AudioIn)
        {
            int maxPin = n->numAudioOuts - 1;
            for (const auto& c : cables)
            {
                if (!c.isMidi && c.srcNodeId == n->id)
                    maxPin = juce::jmax(maxPin, c.srcPin);
            }
            n->numAudioOuts = juce::jlimit(1, kRealChannels, maxPin + 1);
            graphAudioInsCount = n->numAudioOuts;
        }
    }
}

void AyushFXProcessor::connectPins(int srcNodeId, int srcPin, int dstNodeId, int dstPin, bool isMidi)
{
    if (srcNodeId == dstNodeId)
        return;

    const juce::ScopedLock sl(graphLock);

    for (auto it = cables.begin(); it != cables.end(); ++it)
    {
        if (it->srcNodeId == srcNodeId && it->srcPin == srcPin
            && it->dstNodeId == dstNodeId && it->dstPin == dstPin && it->isMidi == isMidi)
        {
            cables.erase(it);
            updateActiveGraphChannelCountsFromConnections();
            return;
        }
    }

    cables.push_back({ srcNodeId, srcPin, isMidi, dstNodeId, dstPin });
    updateActiveGraphChannelCountsFromConnections();
}

void AyushFXProcessor::disconnectDstPin(int dstNodeId, int dstPin, bool isMidi)
{
    const juce::ScopedLock sl(graphLock);
    cables.erase(std::remove_if(cables.begin(), cables.end(),
                               [dstNodeId, dstPin, isMidi](const PatchCable& c)
                               {
                                   return c.dstNodeId == dstNodeId && c.dstPin == dstPin && c.isMidi == isMidi;
                               }),
                 cables.end());
    updateActiveGraphChannelCountsFromConnections();
}

void AyushFXProcessor::clearAllCables()
{
    const juce::ScopedLock sl(graphLock);
    cables.clear();
}

void AyushFXProcessor::autoRouteGraph()
{
    const juce::ScopedLock sl(graphLock);
    cables.clear();

    int inId = -1, outId = -1;
    std::vector<std::shared_ptr<GraphNode>> fxNodes;

    for (const auto& n : nodes)
    {
        if (n == nullptr) continue;
        if (n->type == NodeType::AudioIn) inId = n->id;
        else if (n->type == NodeType::AudioOut) outId = n->id;
        else if (n->type == NodeType::HostedVst3) fxNodes.push_back(n);
    }

    if (inId < 0 || outId < 0)
        return;

    if (fxNodes.empty())
    {
        const int chCount = juce::jmin(graphAudioInsCount, graphAudioOutsCount);
        for (int ch = 0; ch < chCount; ++ch)
            cables.push_back({ inId, ch, false, outId, ch });
        return;
    }

    const int firstIns = juce::jmin(graphAudioInsCount, fxNodes.front()->numAudioIns);
    for (int ch = 0; ch < firstIns; ++ch)
        cables.push_back({ inId, ch, false, fxNodes.front()->id, ch });

    for (size_t i = 0; i + 1 < fxNodes.size(); ++i)
    {
        const int chCount = juce::jmin(fxNodes[i]->numAudioOuts, fxNodes[i + 1]->numAudioIns);
        for (int ch = 0; ch < chCount; ++ch)
            cables.push_back({ fxNodes[i]->id, ch, false, fxNodes[i + 1]->id, ch });
    }

    const int lastOuts = juce::jmin(fxNodes.back()->numAudioOuts, graphAudioOutsCount);
    for (int ch = 0; ch < lastOuts; ++ch)
        cables.push_back({ fxNodes.back()->id, ch, false, outId, ch });

    updateActiveGraphChannelCountsFromConnections();
}

void AyushFXProcessor::gatherNodesLayout()
{
    const juce::ScopedLock sl(graphLock);
    if (nodes.empty()) return;

    int fxIndex = 0;
    int fxTotal = 0;
    for (const auto& n : nodes)
        if (n != nullptr && n->type == NodeType::HostedVst3)
            ++fxTotal;

    for (auto& n : nodes)
    {
        if (n == nullptr) continue;
        if (n->type == NodeType::AudioIn) { n->posX = 0.30f; n->posY = 0.22f; }
        else if (n->type == NodeType::AudioOut) { n->posX = 0.30f; n->posY = 0.64f; }
        else if (n->type == NodeType::MidiIn) { n->posX = 0.64f; n->posY = 0.22f; }
        else if (n->type == NodeType::MidiOut) { n->posX = 0.64f; n->posY = 0.64f; }
        else
        {
            const float t = static_cast<float>(fxIndex + 1) / static_cast<float>(fxTotal + 1);
            n->posX = 0.25f + 0.35f * t;
            n->posY = 0.43f;
            ++fxIndex;
        }
    }
}

int AyushFXProcessor::getConnectedInputPinsCount(int nodeId) const
{
    const juce::ScopedLock sl(graphLock);
    int count = 0;
    for (int pin = 0; pin < kRealChannels; ++pin)
    {
        for (const auto& c : cables)
        {
            if (!c.isMidi && c.dstNodeId == nodeId && c.dstPin == pin)
            {
                ++count;
                break;
            }
        }
    }
    return count;
}

int AyushFXProcessor::getConnectedOutputPinsCount(int nodeId) const
{
    const juce::ScopedLock sl(graphLock);
    int count = 0;
    for (int pin = 0; pin < kRealChannels; ++pin)
    {
        for (const auto& c : cables)
        {
            if (!c.isMidi && c.srcNodeId == nodeId && c.srcPin == pin)
            {
                ++count;
                break;
            }
        }
    }
    return count;
}

bool AyushFXProcessor::isPinConnected(int nodeId, int pin, bool isOutput, bool isMidi) const
{
    const juce::ScopedLock sl(graphLock);
    for (const auto& c : cables)
    {
        if (c.isMidi != isMidi) continue;
        if (isOutput && c.srcNodeId == nodeId && c.srcPin == pin) return true;
        if (!isOutput && c.dstNodeId == nodeId && c.dstPin == pin) return true;
    }
    return false;
}

juce::AudioProcessorValueTreeState::ParameterLayout AyushFXProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "macro_" + juce::String(i + 1), 1 },
            "Macro " + juce::String(i + 1),
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f));
    }
    return { params.begin(), params.end() };
}

void AyushFXProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    fs = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    blockSize = (samplesPerBlock > 0) ? samplesPerBlock : 512;

    graphInBuffer.setSize(kRealChannels, blockSize, false, true, true);
    graphOutBuffer.setSize(kRealChannels, blockSize, false, true, true);

    const juce::ScopedLock sl(graphLock);
    for (auto& n : nodes)
    {
        if (n != nullptr && n->vst3Instance != nullptr)
            n->vst3Instance->prepareToPlay(fs, blockSize);
    }
}

void AyushFXProcessor::releaseResources()
{
    const juce::ScopedLock sl(graphLock);
    for (auto& n : nodes)
    {
        if (n != nullptr && n->vst3Instance != nullptr)
            n->vst3Instance->releaseResources();
    }
}

bool AyushFXProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    int totalIn = 0;
    int totalOut = 0;
    for (const auto& b : layouts.inputBuses)
        totalIn += b.size();
    for (const auto& b : layouts.outputBuses)
        totalOut += b.size();

    return totalIn >= 1 && totalIn <= kRealChannels && totalOut >= 1 && totalOut <= kRealChannels;
}

void AyushFXProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0 || totalIn == 0 || totalOut == 0)
        return;

    if (graphInBuffer.getNumSamples() < numSamples)
        graphInBuffer.setSize(kRealChannels, numSamples, false, true, true);
    if (graphOutBuffer.getNumSamples() < numSamples)
        graphOutBuffer.setSize(kRealChannels, numSamples, false, true, true);

    graphInBuffer.clear();
    graphOutBuffer.clear();

    const int activeIns = juce::jlimit(1, kRealChannels, graphAudioInsCount);
    for (int ch = 0; ch < kRealChannels; ++ch)
    {
        float inPeak = 0.0f;
        if (audioInputsEnabled && ch < activeIns && ch < totalIn)
        {
            graphInBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
            inPeak = buffer.getMagnitude(ch, 0, numSamples);
        }
        inputPeaks[static_cast<size_t>(ch)].store(inPeak);
    }

    const juce::ScopedLock sl(graphLock);

    std::unordered_map<int, juce::AudioBuffer<float>> nodeOutputs;
    std::unordered_map<int, juce::MidiBuffer> nodeMidiOutputs;

    int audioOutId = -1;

    for (const auto& n : nodes)
    {
        if (n == nullptr) continue;
        if (n->type == NodeType::AudioIn)
        {
            juce::AudioBuffer<float> b(kRealChannels, numSamples);
            b.clear();
            for (int c = 0; c < activeIns; ++c)
                b.copyFrom(c, 0, graphInBuffer, c, 0, numSamples);
            nodeOutputs.emplace(n->id, std::move(b));
        }
        else if (n->type == NodeType::AudioOut)
        {
            audioOutId = n->id;
        }
        else if (n->type == NodeType::MidiIn)
        {
            if (midiInputEnabled)
                nodeMidiOutputs.emplace(n->id, midi);
        }
    }

    for (const auto& n : nodes)
    {
        if (n == nullptr || n->type != NodeType::HostedVst3 || n->vst3Instance == nullptr)
            continue;

        const int inPins = juce::jlimit(1, kRealChannels, n->numAudioIns);
        const int outPins = juce::jlimit(1, kRealChannels, n->numAudioOuts);
        const int instIn = juce::jmax(1, n->vst3Instance->getTotalNumInputChannels());
        const int instOut = juce::jmax(1, n->vst3Instance->getTotalNumOutputChannels());
        const int procCh = juce::jlimit(1, kRealChannels, juce::jmax(juce::jmax(inPins, outPins), juce::jmax(instIn, instOut)));

        juce::AudioBuffer<float> procBuf(procCh, numSamples);
        procBuf.clear();

        for (const auto& c : cables)
        {
            if (c.isMidi || c.dstNodeId != n->id)
                continue;
            if (c.dstPin < 0 || c.dstPin >= inPins)
                continue;

            auto it = nodeOutputs.find(c.srcNodeId);
            if (it != nodeOutputs.end() && c.srcPin >= 0 && c.srcPin < it->second.getNumChannels())
            {
                procBuf.addFrom(c.dstPin, 0, it->second, c.srcPin, 0, numSamples);
            }
        }

        juce::MidiBuffer nodeMidi;
        for (const auto& c : cables)
        {
            if (c.isMidi && c.dstNodeId == n->id)
            {
                auto mit = nodeMidiOutputs.find(c.srcNodeId);
                if (mit != nodeMidiOutputs.end())
                    nodeMidi.addEvents(mit->second, 0, numSamples, 0);
            }
        }

        if (!n->bypassed && !n->muted)
        {
            n->vst3Instance->processBlock(procBuf, nodeMidi);
        }
        else if (n->muted)
        {
            procBuf.clear();
        }

        juce::AudioBuffer<float> outBuf(outPins, numSamples);
        outBuf.clear();
        for (int c = 0; c < outPins && c < procCh; ++c)
            outBuf.copyFrom(c, 0, procBuf, c, 0, numSamples);

        nodeOutputs.emplace(n->id, std::move(outBuf));
        nodeMidiOutputs.emplace(n->id, std::move(nodeMidi));
    }

    if (audioOutId >= 0 && audioOutputsEnabled)
    {
        for (const auto& c : cables)
        {
            if (c.isMidi || c.dstNodeId != audioOutId)
                continue;
            if (c.dstPin < 0 || c.dstPin >= kRealChannels)
                continue;

            auto it = nodeOutputs.find(c.srcNodeId);
            if (it != nodeOutputs.end() && c.srcPin >= 0 && c.srcPin < it->second.getNumChannels())
            {
                graphOutBuffer.addFrom(c.dstPin, 0, it->second, c.srcPin, 0, numSamples);
            }
        }
    }

    juce::MidiBuffer finalMidiOut;
    if (midiOutputEnabled)
    {
        for (const auto& n : nodes)
        {
            if (n != nullptr && n->type == NodeType::MidiOut)
            {
                for (const auto& c : cables)
                {
                    if (c.isMidi && c.dstNodeId == n->id)
                    {
                        auto mit = nodeMidiOutputs.find(c.srcNodeId);
                        if (mit != nodeMidiOutputs.end())
                            finalMidiOut.addEvents(mit->second, 0, numSamples, 0);
                    }
                }
            }
        }
    }
    midi.swapWith(finalMidiOut);

    buffer.clear();
    const int activeOuts = juce::jlimit(1, kRealChannels, graphAudioOutsCount);
    for (int ch = 0; ch < totalOut; ++ch)
    {
        float outPeak = 0.0f;
        if (audioOutputsEnabled && ch < activeOuts && ch < kRealChannels)
        {
            buffer.copyFrom(ch, 0, graphOutBuffer, ch, 0, numSamples);
            outPeak = buffer.getMagnitude(ch, 0, numSamples);
        }
        if (ch < kRealChannels)
            outputPeaks[static_cast<size_t>(ch)].store(outPeak);
    }
}

juce::AudioProcessorEditor* AyushFXProcessor::createEditor()
{
    return new AyushFXEditor(*this);
}

void AyushFXProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("graphName", graphName, nullptr);
    state.setProperty("graphAudioIns", graphAudioInsCount, nullptr);
    state.setProperty("graphAudioOuts", graphAudioOutsCount, nullptr);
    state.setProperty("vst3Paths", customVst3Paths.joinIntoString(";"), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void AyushFXProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        graphName = vt.getProperty("graphName", "Graph 1").toString();
        graphAudioInsCount = juce::jlimit(1, kRealChannels, static_cast<int>(vt.getProperty("graphAudioIns", 2)));
        graphAudioOutsCount = juce::jlimit(1, kRealChannels, static_cast<int>(vt.getProperty("graphAudioOuts", 2)));
        const auto pathsStr = vt.getProperty("vst3Paths", "").toString();
        if (pathsStr.isNotEmpty())
            customVst3Paths = juce::StringArray::fromTokens(pathsStr, ";", "");
        apvts.replaceState(vt);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AyushFXProcessor();
}
