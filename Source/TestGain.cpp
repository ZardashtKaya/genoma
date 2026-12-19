#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;
#include <GainPluginDemo.h>
AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new GainProcessor();
}
