#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>
#include <memory>
#include <cmath>
#include <atomic>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

class AyushFXProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kRealChannels = 16;
    static constexpr int kMaxGraphNodes = 24;

    enum class NodeType
    {
        AudioIn,
        AudioOut,
        MidiIn,
        MidiOut,
        HostedVst3
    };

    enum class ChannelLayoutMode
    {
        Mono = 1,
        Stereo = 2,
        Quad = 4,
        Surround51 = 6,
        Surround71 = 8,
        Surround714 = 12,
        Surround916 = 16
    };

    struct GraphNode
    {
        int id = 0;
        NodeType type = NodeType::AudioIn;
        juce::String name;
        juce::String vendor;
        juce::String filePath;
        int numAudioIns = 2;
        int numAudioOuts = 2;
        bool hasMidiIn = true;
        bool hasMidiOut = false;
        ChannelLayoutMode layoutMode = ChannelLayoutMode::Stereo;
        float posX = 0.25f;
        float posY = 0.28f;
        bool bypassed = false;
        bool muted = false;
        std::unique_ptr<juce::AudioPluginInstance> vst3Instance;
        std::unique_ptr<juce::AudioProcessorEditor> vst3Editor;
        std::unique_ptr<juce::DocumentWindow> vst3Window;
    };

    struct PatchCable
    {
        int srcNodeId = -1;
        int srcPin = 0;
        bool isMidi = false;
        int dstNodeId = -1;
        int dstPin = 0;
    };

    AyushFXProcessor();
    ~AyushFXProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
   #endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    static int layoutToChannels(ChannelLayoutMode mode) noexcept;
    static juce::String layoutToName(ChannelLayoutMode mode);

    juce::StringArray getVst3SearchPaths() const;
    void addCustomVst3Path(const juce::String& folderPath);
    void scanSystemVst3Plugins();
    const juce::OwnedArray<juce::PluginDescription>& getScannedVst3List() const noexcept { return scannedVst3s; }

    bool addVst3NodeToGraph(const juce::PluginDescription& desc, float xNorm, float yNorm, juce::String& errOut);
    bool addVst3FileToGraph(const juce::File& vst3File, float xNorm, float yNorm, juce::String& errOut);
    void setNodeChannelLayout(int nodeId, ChannelLayoutMode mode);
    void setGraphAudioInCount(int count);
    void setGraphAudioOutCount(int count);
    void removeNode(int nodeId);
    void openVst3EditorWindow(int nodeId);

    void connectPins(int srcNodeId, int srcPin, int dstNodeId, int dstPin, bool isMidi = false);
    void disconnectDstPin(int dstNodeId, int dstPin, bool isMidi = false);
    void clearAllCables();
    void autoRouteGraph();
    void gatherNodesLayout();

    int getConnectedInputPinsCount(int nodeId) const;
    int getConnectedOutputPinsCount(int nodeId) const;
    bool isPinConnected(int nodeId, int pin, bool isOutput, bool isMidi) const;

    float getInputPeak(int ch) const noexcept
    {
        if (ch < 0 || ch >= kRealChannels) return 0.0f;
        return inputPeaks[static_cast<size_t>(ch)].load();
    }

    float getOutputPeak(int ch) const noexcept
    {
        if (ch < 0 || ch >= kRealChannels) return 0.0f;
        return outputPeaks[static_cast<size_t>(ch)].load();
    }

    bool audioInputsEnabled = true;
    bool audioOutputsEnabled = true;
    bool midiInputEnabled = true;
    bool midiOutputEnabled = true;
    int graphAudioInsCount = 2;
    int graphAudioOutsCount = 2;
    int graphMidiInsCount = 1;
    int graphMidiOutsCount = 1;
    juce::String graphName = "Graph 1";

    juce::CriticalSection graphLock;
    std::vector<std::shared_ptr<GraphNode>> nodes;
    std::vector<PatchCable> cables;
    juce::StringArray customVst3Paths;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void initDefaultGraph();
    void applyLayoutToHostedInstance(GraphNode& node, int numCh);
    void updateActiveGraphChannelCountsFromConnections();

    juce::AudioPluginFormatManager formatManager;
    juce::OwnedArray<juce::PluginDescription> scannedVst3s;
    juce::KnownPluginList knownPlugins;

    std::array<std::atomic<float>, kRealChannels> inputPeaks {};
    std::array<std::atomic<float>, kRealChannels> outputPeaks {};

    double fs = 48000.0;
    int blockSize = 512;
    int nextNodeId = 1;

    juce::AudioBuffer<float> graphInBuffer;
    juce::AudioBuffer<float> graphOutBuffer;
    juce::MidiBuffer graphMidiBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AyushFXProcessor)
};
