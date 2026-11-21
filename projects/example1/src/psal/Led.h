#ifndef PSAL_LED_h
#define PSAL_LED_h

namespace app {
	class LedModule;
} // namespace app

namespace psal {

	/// The board LED (Nucleo-H533RE: LD2, green, PA5).
	class Led final {
	private:
		static void toggle() noexcept;

		friend class ::app::LedModule;
	};
} // namespace psal

#endif // PSAL_LED_h
