#include <juce_audio_utils/juce_audio_utils.h>
#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#include <iostream>

namespace {
constexpr AudioUnitPropertyID observedProperties[]{kAudioUnitProperty_ClassInfo,
    kAudioUnitProperty_PresentPreset, kAudioUnitProperty_ParameterList,
    kAudioUnitProperty_ParameterInfo, kAudioUnitProperty_Latency};

struct Changes {
    std::atomic<int> state{0}, presets{0}, parameters{0}, latency{0};
    static void receive(void* context, AudioUnit, AudioUnitPropertyID id,
                        AudioUnitScope scope, AudioUnitElement element) {
        if (scope != kAudioUnitScope_Global || element != 0) return;
        auto& self = *static_cast<Changes*>(context);
        switch (id) {
            case kAudioUnitProperty_ClassInfo: ++self.state; break;
            case kAudioUnitProperty_PresentPreset: ++self.presets; break;
            case kAudioUnitProperty_ParameterList:
            case kAudioUnitProperty_ParameterInfo: ++self.parameters; break;
            case kAudioUnitProperty_Latency: ++self.latency; break;
        }
    }
};

std::unique_ptr<juce::XmlElement> readSession(AudioUnit unit) {
    CFPropertyListRef state = nullptr;
    UInt32 size = sizeof(state);
    if (AudioUnitGetProperty(unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0,
                             &state, &size) != noErr || state == nullptr) return {};
    const juce::ScopeGuard release{[&]{ CFRelease(state); }};
    if (CFGetTypeID(state) != CFDictionaryGetTypeID()) return {};
    auto* data = static_cast<CFDataRef>(CFDictionaryGetValue(static_cast<CFDictionaryRef>(state),
                                                             CFSTR("jucePluginState")));
    if (data == nullptr || CFGetTypeID(data) != CFDataGetTypeID()) return {};
    return juce::AudioProcessor::getXmlFromBinary(CFDataGetBytePtr(data), int(CFDataGetLength(data)));
}

bool hasAuroraFavourite(const juce::XmlElement& session) {
    for (auto* entry : session.getChildIterator())
        if (entry->hasTagName("fav") && entry->getStringAttribute("path") == "Aurora Felt") return true;
    return false;
}

int failure(const char* operation, OSStatus status = 0) {
    std::cerr << "LibraryAU: " << operation << " (" << status << ")\n";
    return 1;
}
}

int testLibraryAU(const juce::File& bundleDirectory) {
    @autoreleasepool {
        // Register this build only within the test process. No AU discovery or installation.
        NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:bundleDirectory.getFullPathName().toRawUTF8()]];
        auto bundle = CFBundleCreate(nullptr, (__bridge CFURLRef)url);
        if (bundle == nullptr) return failure("open component bundle");
        const juce::ScopeGuard releaseBundle{[&]{ CFRelease(bundle); }};
        if (!CFBundleLoadExecutable(bundle)) return failure("load AU executable");
        NSDictionary* plist = (__bridge NSDictionary*)CFBundleGetInfoDictionary(bundle);
        NSDictionary* entry = [plist[@"AudioComponents"] firstObject];
        NSString* symbol = entry[@"factoryFunction"];
        if (symbol == nil) return failure("read AU factory name");
        auto factory = reinterpret_cast<AudioComponentFactoryFunction>(
            CFBundleGetFunctionPointerForName(bundle, (__bridge CFStringRef)symbol));
        if (factory == nullptr) return failure("resolve AU factory");
        const AudioComponentDescription description{kAudioUnitType_MusicDevice, 'SzRb', 'Lbms', 0, 0};
        auto component = AudioComponentRegister(&description, CFSTR("Liberty: SFZ Reborn test"),
                                                [entry[@"version"] unsignedIntValue], factory);
        if (component == nullptr) return failure("register process-local AU");
        AudioUnit unit = nullptr;
        auto status = AudioComponentInstanceNew(component, &unit);
        if (status != noErr) return failure("instantiate AU", status);
        const juce::ScopeGuard dispose{[&]{ AudioComponentInstanceDispose(unit); }};
        status = AudioUnitInitialize(unit);
        if (status != noErr) return failure("initialize AU", status);
        const juce::ScopeGuard uninitialise{[&]{ AudioUnitUninitialize(unit); }};

        // The pinned JUCE AU exposes the processor in the first slot of this
        // property for its own Cocoa editor factory. Invoke the bundle's virtual
        // editor methods without attaching a native window on the CI machine.
        void* pointers[2]{};
        UInt32 size = sizeof(pointers);
        constexpr AudioUnitPropertyID juceProcessorProperty = 0x1a45ffe9;
        status = AudioUnitGetProperty(unit, juceProcessorProperty, kAudioUnitScope_Global, 0,
                                      pointers, &size);
        if (status != noErr || size != sizeof(pointers) || pointers[0] == nullptr)
            return failure("get AU processor", status);
        auto& processor = *static_cast<juce::AudioProcessor*>(pointers[0]);
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
        if (editor == nullptr) return failure("create AU editor");
        auto* messages = juce::MessageManager::getInstance();
        messages->runDispatchLoopUntil(30);
        auto initial = readSession(unit);
        if (!initial || hasAuroraFavourite(*initial)) return failure("unexpected initial AU session");

        Changes changes;
        size_t attached = 0;
        const juce::ScopeGuard removeListeners{[&]{
            for (size_t i = 0; i < attached; ++i)
                AudioUnitRemovePropertyListenerWithUserData(unit, observedProperties[i], &Changes::receive, &changes);
        }};
        for (auto property : observedProperties) {
            status = AudioUnitAddPropertyListener(unit, property, &Changes::receive, &changes);
            if (status != noErr) return failure("attach AU property listener", status);
            ++attached;
        }
        const auto point = juce::Point<float>(332, 522) * (editor->getWidth() / 1866.f);
        const auto time = juce::Time::getCurrentTime();
        const juce::MouseEvent event(juce::Desktop::getInstance().getMainMouseSource(), point,
            juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, editor.get(), editor.get(),
            time, point, time, 1, false);
        editor->mouseDown(event);
        editor->mouseUp(event);

        const auto timeout = juce::Time::getMillisecondCounterHiRes() + 2000;
        do { messages->runDispatchLoopUntil(20); }
        while (changes.state == 0 && juce::Time::getMillisecondCounterHiRes() < timeout);
        auto saved = readSession(unit);
        if (!saved || !hasAuroraFavourite(*saved)) return failure("AU session did not save favourite");
        if (changes.state == 0) return failure("no ClassInfo change for favourite");
        if (changes.presets || changes.parameters || changes.latency)
            return failure("unrelated AU properties reported for favourite");
    }
    std::cout << "AUv2 host received ClassInfo and read the changed favourite\n";
    return 0;
}
