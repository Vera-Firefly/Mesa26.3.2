#include "egl_dri2.h"
#include "dri_drawable.h"

extern unsigned dri_get_vtest_frontbuffer(struct dri_drawable *drawable);
PUBLIC unsigned MesaEGLGetVtestFrontbuffer(EGLDisplay display, EGLSurface surface);

PUBLIC unsigned
MesaEGLGetVtestFrontbuffer(EGLDisplay display, EGLSurface surface)
{
   _EGLDisplay *disp = _eglLockDisplay(display);
   unsigned handle = 0;
   if (disp && disp->Initialized) {
      _EGLSurface *surf = _eglLookupSurface(surface, disp);
      if (surf && surf->Type == EGL_PBUFFER_BIT) {
         struct dri_drawable *drawable = dri2_surface_get_dri_drawable(surf);
         if (drawable)
            handle = dri_get_vtest_frontbuffer(drawable);
      }
   }
   if (disp)
      _eglUnlockDisplay(disp);
   return handle;
}
