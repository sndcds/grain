#pragma once

#include <Grain.hpp>

namespace Demo {

class TextFieldWindow {
  public:
    explicit TextFieldWindow(Grain::App& app);

  private:
    // Keep styles alive while the window and its components exist.
    Grain::UIStyles styles_;

    // The App owns the actual Window.
    Grain::Window* window_ = nullptr;

    Grain::Label* numeric_value_label_ = nullptr;

    // Declared last so it disconnects before the demo's other members die.
    Grain::Events::Emitter<Grain::FixValue>::ScopedConnection numeric_value_connection_;
};

} // namespace Demo