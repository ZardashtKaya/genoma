#include "Mixer.h"
#include "Tests.h"
namespace genoma {
class Window : public DocumentWindow {
  public:
    Window() : DocumentWindow("Genoma", bg, allButtons) {
        setUsingNativeTitleBar(true);
        setResizable(true, false);
        setResizeLimits(920, 620, 2560, 1600);
        auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
        setContentOwned(new Studio(), true);
        centreWithSize(jmin(1320, area.getWidth() - 40), jmin(850, area.getHeight() - 64));
        setVisible(true);
        getContentComponent()->grabKeyboardFocus();
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
};
class App : public JUCEApplication {
    std::unique_ptr<Window> window;

  public:
    const String getApplicationName() override { return "Genoma"; }
    const String getApplicationVersion() override { return "0.1"; }
    void initialise(const String& args) override {
        if (args.startsWith("--test")) {
            setApplicationReturnValue(runTests(args));
            quit();
            return;
        }
        window = std::make_unique<Window>();
    }
    void systemRequestedQuit() override {
        if (!window) {
            quit();
            return;
        }
        static_cast<Studio*>(window->getContentComponent())->beforeReplacing([] { JUCEApplication::quit(); });
    }
    void shutdown() override { window.reset(); }
};
} // namespace genoma
START_JUCE_APPLICATION(genoma::App)
