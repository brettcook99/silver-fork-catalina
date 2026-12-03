#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

std::function<void()> showMacEditorPanel(juce::Component *editor, int mode,
  const juce::String &title, const juce::String &start, const juce::String &devices,
  double rate, int blockSize, std::function<void(const char *)> reply);
