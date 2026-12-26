// Android has no desktop OpenGL 1.1: the legacy renderer is not available there.
#include "Renderer.h"

namespace tw {
Renderer* createRendererLegacyGL() { return nullptr; }
}  // namespace tw
