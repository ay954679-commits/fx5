#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <array>
#include <memory>

class AyushFXEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit AyushFXEditor(AyushFXProcessor&);
    ~AyushFXEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    void drawTopTransportBar(juce::Graphics& g, juce::Rectangle<int> area);
    void drawLeftSidebar(juce::Graphics& g, juce::Rectangle<int> area);
    void drawGraphCanvas(juce::Graphics& g, juce::Rectangle<int> area);
    void drawBottomMacroBar(juce::Graphics& g, juce::Rectangle<int> area);

    juce::Rectangle<float> getNodeBounds(const AyushFXProcessor::GraphNode& node) const;
    juce::Point<float> getAudioPinCenter(const AyushFXProcessor::GraphNode& node, int pinIndex, bool isOutput) const;
    juce::Point<float> getMidiPinCenter(const AyushFXProcessor::GraphNode& node, bool isOutput) const;
    juce::Rectangle<float> getGearBtnBounds(juce::Rectangle<float> nb) const;
    juce::Rectangle<float> getMuteBtnBounds(juce::Rectangle<float> nb) const;
    juce::Rectangle<float> getPowerBtnBounds(juce::Rectangle<float> nb) const;

    void openGraphContextMenu(juce::Point<int> screenPos);
    void openNodeSettingsMenu(int nodeId, juce::Point<int> screenPos);
    void openVst3PathManagerDialog();

    AyushFXProcessor& audioProcessor;

    juce::Rectangle<int> topBarBounds;
    juce::Rectangle<int> sidebarBounds;
    juce::Rectangle<int> canvasBounds;
    juce::Rectangle<int> bottomBarBounds;

    juce::Rectangle<int> audioInMinusBtn, audioInPlusBtn;
    juce::Rectangle<int> audioOutMinusBtn, audioOutPlusBtn;
    juce::Rectangle<int> clearCablesBtn, autoRouteBtn;

    int draggedNodeId = -1;
    juce::Point<float> dragNodeOffset;

    bool isPatchingCable = false;
    int patchSrcNodeId = -1;
    int patchSrcPin = -1;
    bool patchSrcIsOutput = true;
    bool patchSrcIsMidi = false;
    juce::Point<float> patchDragCurrentPos;

    std::array<juce::Slider, 8> macroSliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 8> macroAttachments;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AyushFXEditor)
};
