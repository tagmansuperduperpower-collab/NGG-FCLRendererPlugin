// Auto-generated EGL shim for lightRenDererv1.
// Forwards every EGL entry point to the system libEGL and intercepts buffer
// swaps so the native gl4es plugin can run its spatial upscaler right before
// presentation.
#define _GNU_SOURCE
#define EGL_EGLEXT_PROTOTYPES 1
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <dlfcn.h>
#include <link.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <android/log.h>

#define NGG_TAG "NGGShim"
#define NGG_PUBLIC __attribute__((visibility("default")))

typedef struct {
    const char* name;
    void* fn;
} ngg_wrap_entry_t;

static void* g_real_egl = NULL;
static int g_real_tried = 0;
static void* g_gl4es = NULL;
static void* g_swap_pre = NULL;
static void* g_swap_post = NULL;
static void (*g_shim_log)(const char*) = NULL;
static pthread_mutex_t g_init_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_init_done = 0;

static void shim_log(const char* msg) {
    if (g_shim_log) {
        g_shim_log(msg);
    } else {
        __android_log_print(ANDROID_LOG_INFO, NGG_TAG, "%s", msg);
    }
}

static int find_gl4es_cb(struct dl_phdr_info* info, size_t size, void* data) {
    (void)size;
    char** out_path = (char**)data;
    if (!info->dlpi_name || !info->dlpi_name[0]) return 0;
    if (strstr(info->dlpi_name, "libng_gl4es.so")) {
        *out_path = strdup(info->dlpi_name);
        return 1;
    }
    return 0;
}

static void resolve_gl4es_locked(void) {
    if (g_gl4es) return;

    // 1) Already exported globally?
    void* p_pre = dlsym(RTLD_DEFAULT, "ngg_swap_pre");
    void* p_post = dlsym(RTLD_DEFAULT, "ngg_swap_post");
    if (p_pre && p_post) {
        g_swap_pre = p_pre;
        g_swap_post = p_post;
        g_shim_log = (void (*)(const char*))dlsym(RTLD_DEFAULT, "ngg_shim_log");
        g_gl4es = RTLD_DEFAULT;
    }

    // 2) Find the loaded libng_gl4es.so by walking loaded objects.
    if (!g_gl4es) {
        char* path = NULL;
        dl_iterate_phdr(find_gl4es_cb, &path);
        if (path) {
            void* h = dlopen(path, RTLD_NOW | RTLD_NOLOAD);
            if (h) {
                p_pre = dlsym(h, "ngg_swap_pre");
                p_post = dlsym(h, "ngg_swap_post");
                if (p_pre && p_post) {
                    g_gl4es = h;
                    g_swap_pre = p_pre;
                    g_swap_post = p_post;
                    g_shim_log = (void (*)(const char*))dlsym(h, "ngg_shim_log");
                }
            }
            free(path);
        }
    }

    // 3) Sibling of this shim library.
    if (!g_gl4es) {
        Dl_info self;
        if (dladdr((void*)&resolve_gl4es_locked, &self) && self.dli_fname) {
            char buf[1024];
            const char* slash = strrchr(self.dli_fname, '/');
            if (slash) {
                size_t dir = (size_t)(slash - self.dli_fname + 1);
                if (dir + 32 < sizeof(buf)) {
                    memcpy(buf, self.dli_fname, dir);
                    strcpy(buf + dir, "libng_gl4es.so");
                    void* h = dlopen(buf, RTLD_NOW | RTLD_NOLOAD);
                    if (h) {
                        p_pre = dlsym(h, "ngg_swap_pre");
                        p_post = dlsym(h, "ngg_swap_post");
                        if (p_pre && p_post) {
                            g_gl4es = h;
                            g_swap_pre = p_pre;
                            g_swap_post = p_post;
                            g_shim_log = (void (*)(const char*))dlsym(h, "ngg_shim_log");
                        }
                    }
                }
            }
        }
    }
}

static void ensure_real_locked(void) {
    if (g_real_tried) return;
    g_real_tried = 1;
    static const char* paths[] = {
        "/system/lib64/libEGL.so",
        "/apex/com.android.runtime/lib64/bionic/libEGL.so",
        "/system/product/lib64/libEGL.so",
        "/system_ext/lib64/libEGL.so",
        NULL
    };
    for (int i = 0; paths[i]; ++i) {
        g_real_egl = dlopen(paths[i], RTLD_NOW | RTLD_LOCAL);
        if (g_real_egl) break;
    }
    if (!g_real_egl) {
        // Last resort: already-loaded system libEGL (never load by bare name,
        // that could resolve back to this shim).
        g_real_egl = dlopen("libEGL.so", RTLD_NOW | RTLD_LOCAL | RTLD_NOLOAD);
    }
    resolve_gl4es_locked();
    if (g_gl4es && g_swap_pre && g_swap_post) {
        shim_log("real libEGL loaded, gl4es swap hooks resolved");
    } else if (g_real_egl) {
        shim_log("real libEGL loaded, gl4es hooks NOT found");
    } else {
        shim_log("failed to load system libEGL");
    }
    if (!g_init_done) g_init_done = 1;
}

static void ensure_real(void) {
    if (g_real_tried) return;
    pthread_mutex_lock(&g_init_lock);
    ensure_real_locked();
    pthread_mutex_unlock(&g_init_lock);
}

static void resolve_late(void) {
    if (g_gl4es) return;
    pthread_mutex_lock(&g_init_lock);
    resolve_gl4es_locked();
    pthread_mutex_unlock(&g_init_lock);
}

typedef __eglMustCastToProperFunctionPointerType (*ngg_real_getproc_t)(const char*);

static void* ngg_real_sym(const char* name) {
    ensure_real();
    if (!g_real_egl) return NULL;
    void* p = dlsym(g_real_egl, name);
    if (!p) {
        static ngg_real_getproc_t real_gp = NULL;
        if (!real_gp) real_gp = (ngg_real_getproc_t)dlsym(g_real_egl, "eglGetProcAddress");
        if (real_gp) p = (void*)real_gp(name);
    }
    return p;
}

// ---- Forwarded EGL entry points ----
typedef EGLBoolean (*ngg_fn_eglChooseConfig)(EGLDisplay dpy, const EGLint *attrib_list, EGLConfig *configs, EGLint config_size, EGLint *num_config);
static ngg_fn_eglChooseConfig g_eglChooseConfig = NULL;
NGG_PUBLIC EGLBoolean eglChooseConfig(EGLDisplay dpy, const EGLint *attrib_list, EGLConfig *configs, EGLint config_size, EGLint *num_config) {
    ensure_real();
    if (!g_eglChooseConfig) g_eglChooseConfig = (ngg_fn_eglChooseConfig)ngg_real_sym("eglChooseConfig");
    if (!g_eglChooseConfig) return (EGLBoolean)0;
    return g_eglChooseConfig(dpy, attrib_list, configs, config_size, num_config);
}

typedef EGLBoolean (*ngg_fn_eglCopyBuffers)(EGLDisplay dpy, EGLSurface surface, EGLNativePixmapType target);
static ngg_fn_eglCopyBuffers g_eglCopyBuffers = NULL;
NGG_PUBLIC EGLBoolean eglCopyBuffers(EGLDisplay dpy, EGLSurface surface, EGLNativePixmapType target) {
    ensure_real();
    if (!g_eglCopyBuffers) g_eglCopyBuffers = (ngg_fn_eglCopyBuffers)ngg_real_sym("eglCopyBuffers");
    if (!g_eglCopyBuffers) return (EGLBoolean)0;
    return g_eglCopyBuffers(dpy, surface, target);
}

typedef EGLContext (*ngg_fn_eglCreateContext)(EGLDisplay dpy, EGLConfig config, EGLContext share_context, const EGLint *attrib_list);
static ngg_fn_eglCreateContext g_eglCreateContext = NULL;
NGG_PUBLIC EGLContext eglCreateContext(EGLDisplay dpy, EGLConfig config, EGLContext share_context, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateContext) g_eglCreateContext = (ngg_fn_eglCreateContext)ngg_real_sym("eglCreateContext");
    if (!g_eglCreateContext) return (EGLContext)0;
    return g_eglCreateContext(dpy, config, share_context, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreatePbufferSurface)(EGLDisplay dpy, EGLConfig config, const EGLint *attrib_list);
static ngg_fn_eglCreatePbufferSurface g_eglCreatePbufferSurface = NULL;
NGG_PUBLIC EGLSurface eglCreatePbufferSurface(EGLDisplay dpy, EGLConfig config, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreatePbufferSurface) g_eglCreatePbufferSurface = (ngg_fn_eglCreatePbufferSurface)ngg_real_sym("eglCreatePbufferSurface");
    if (!g_eglCreatePbufferSurface) return (EGLSurface)0;
    return g_eglCreatePbufferSurface(dpy, config, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreatePixmapSurface)(EGLDisplay dpy, EGLConfig config, EGLNativePixmapType pixmap, const EGLint *attrib_list);
static ngg_fn_eglCreatePixmapSurface g_eglCreatePixmapSurface = NULL;
NGG_PUBLIC EGLSurface eglCreatePixmapSurface(EGLDisplay dpy, EGLConfig config, EGLNativePixmapType pixmap, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreatePixmapSurface) g_eglCreatePixmapSurface = (ngg_fn_eglCreatePixmapSurface)ngg_real_sym("eglCreatePixmapSurface");
    if (!g_eglCreatePixmapSurface) return (EGLSurface)0;
    return g_eglCreatePixmapSurface(dpy, config, pixmap, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreateWindowSurface)(EGLDisplay dpy, EGLConfig config, EGLNativeWindowType win, const EGLint *attrib_list);
static ngg_fn_eglCreateWindowSurface g_eglCreateWindowSurface = NULL;
NGG_PUBLIC EGLSurface eglCreateWindowSurface(EGLDisplay dpy, EGLConfig config, EGLNativeWindowType win, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateWindowSurface) g_eglCreateWindowSurface = (ngg_fn_eglCreateWindowSurface)ngg_real_sym("eglCreateWindowSurface");
    if (!g_eglCreateWindowSurface) return (EGLSurface)0;
    return g_eglCreateWindowSurface(dpy, config, win, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglDestroyContext)(EGLDisplay dpy, EGLContext ctx);
static ngg_fn_eglDestroyContext g_eglDestroyContext = NULL;
NGG_PUBLIC EGLBoolean eglDestroyContext(EGLDisplay dpy, EGLContext ctx) {
    ensure_real();
    if (!g_eglDestroyContext) g_eglDestroyContext = (ngg_fn_eglDestroyContext)ngg_real_sym("eglDestroyContext");
    if (!g_eglDestroyContext) return (EGLBoolean)0;
    return g_eglDestroyContext(dpy, ctx);
}

typedef EGLBoolean (*ngg_fn_eglDestroySurface)(EGLDisplay dpy, EGLSurface surface);
static ngg_fn_eglDestroySurface g_eglDestroySurface = NULL;
NGG_PUBLIC EGLBoolean eglDestroySurface(EGLDisplay dpy, EGLSurface surface) {
    ensure_real();
    if (!g_eglDestroySurface) g_eglDestroySurface = (ngg_fn_eglDestroySurface)ngg_real_sym("eglDestroySurface");
    if (!g_eglDestroySurface) return (EGLBoolean)0;
    return g_eglDestroySurface(dpy, surface);
}

typedef EGLBoolean (*ngg_fn_eglGetConfigAttrib)(EGLDisplay dpy, EGLConfig config, EGLint attribute, EGLint *value);
static ngg_fn_eglGetConfigAttrib g_eglGetConfigAttrib = NULL;
NGG_PUBLIC EGLBoolean eglGetConfigAttrib(EGLDisplay dpy, EGLConfig config, EGLint attribute, EGLint *value) {
    ensure_real();
    if (!g_eglGetConfigAttrib) g_eglGetConfigAttrib = (ngg_fn_eglGetConfigAttrib)ngg_real_sym("eglGetConfigAttrib");
    if (!g_eglGetConfigAttrib) return (EGLBoolean)0;
    return g_eglGetConfigAttrib(dpy, config, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglGetConfigs)(EGLDisplay dpy, EGLConfig *configs, EGLint config_size, EGLint *num_config);
static ngg_fn_eglGetConfigs g_eglGetConfigs = NULL;
NGG_PUBLIC EGLBoolean eglGetConfigs(EGLDisplay dpy, EGLConfig *configs, EGLint config_size, EGLint *num_config) {
    ensure_real();
    if (!g_eglGetConfigs) g_eglGetConfigs = (ngg_fn_eglGetConfigs)ngg_real_sym("eglGetConfigs");
    if (!g_eglGetConfigs) return (EGLBoolean)0;
    return g_eglGetConfigs(dpy, configs, config_size, num_config);
}

typedef EGLDisplay (*ngg_fn_eglGetCurrentDisplay)(void);
static ngg_fn_eglGetCurrentDisplay g_eglGetCurrentDisplay = NULL;
NGG_PUBLIC EGLDisplay eglGetCurrentDisplay(void) {
    ensure_real();
    if (!g_eglGetCurrentDisplay) g_eglGetCurrentDisplay = (ngg_fn_eglGetCurrentDisplay)ngg_real_sym("eglGetCurrentDisplay");
    if (!g_eglGetCurrentDisplay) return (EGLDisplay)0;
    return g_eglGetCurrentDisplay();
}

typedef EGLSurface (*ngg_fn_eglGetCurrentSurface)(EGLint readdraw);
static ngg_fn_eglGetCurrentSurface g_eglGetCurrentSurface = NULL;
NGG_PUBLIC EGLSurface eglGetCurrentSurface(EGLint readdraw) {
    ensure_real();
    if (!g_eglGetCurrentSurface) g_eglGetCurrentSurface = (ngg_fn_eglGetCurrentSurface)ngg_real_sym("eglGetCurrentSurface");
    if (!g_eglGetCurrentSurface) return (EGLSurface)0;
    return g_eglGetCurrentSurface(readdraw);
}

typedef EGLDisplay (*ngg_fn_eglGetDisplay)(EGLNativeDisplayType display_id);
static ngg_fn_eglGetDisplay g_eglGetDisplay = NULL;
NGG_PUBLIC EGLDisplay eglGetDisplay(EGLNativeDisplayType display_id) {
    ensure_real();
    if (!g_eglGetDisplay) g_eglGetDisplay = (ngg_fn_eglGetDisplay)ngg_real_sym("eglGetDisplay");
    if (!g_eglGetDisplay) return (EGLDisplay)0;
    return g_eglGetDisplay(display_id);
}

typedef EGLint (*ngg_fn_eglGetError)(void);
static ngg_fn_eglGetError g_eglGetError = NULL;
NGG_PUBLIC EGLint eglGetError(void) {
    ensure_real();
    if (!g_eglGetError) g_eglGetError = (ngg_fn_eglGetError)ngg_real_sym("eglGetError");
    if (!g_eglGetError) return (EGLint)0;
    return g_eglGetError();
}

typedef EGLBoolean (*ngg_fn_eglInitialize)(EGLDisplay dpy, EGLint *major, EGLint *minor);
static ngg_fn_eglInitialize g_eglInitialize = NULL;
NGG_PUBLIC EGLBoolean eglInitialize(EGLDisplay dpy, EGLint *major, EGLint *minor) {
    ensure_real();
    if (!g_eglInitialize) g_eglInitialize = (ngg_fn_eglInitialize)ngg_real_sym("eglInitialize");
    if (!g_eglInitialize) return (EGLBoolean)0;
    return g_eglInitialize(dpy, major, minor);
}

typedef EGLBoolean (*ngg_fn_eglMakeCurrent)(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx);
static ngg_fn_eglMakeCurrent g_eglMakeCurrent = NULL;
NGG_PUBLIC EGLBoolean eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx) {
    ensure_real();
    if (!g_eglMakeCurrent) g_eglMakeCurrent = (ngg_fn_eglMakeCurrent)ngg_real_sym("eglMakeCurrent");
    if (!g_eglMakeCurrent) return (EGLBoolean)0;
    return g_eglMakeCurrent(dpy, draw, read, ctx);
}

typedef EGLBoolean (*ngg_fn_eglQueryContext)(EGLDisplay dpy, EGLContext ctx, EGLint attribute, EGLint *value);
static ngg_fn_eglQueryContext g_eglQueryContext = NULL;
NGG_PUBLIC EGLBoolean eglQueryContext(EGLDisplay dpy, EGLContext ctx, EGLint attribute, EGLint *value) {
    ensure_real();
    if (!g_eglQueryContext) g_eglQueryContext = (ngg_fn_eglQueryContext)ngg_real_sym("eglQueryContext");
    if (!g_eglQueryContext) return (EGLBoolean)0;
    return g_eglQueryContext(dpy, ctx, attribute, value);
}

typedef const char * (*ngg_fn_eglQueryString)(EGLDisplay dpy, EGLint name);
static ngg_fn_eglQueryString g_eglQueryString = NULL;
NGG_PUBLIC const char * eglQueryString(EGLDisplay dpy, EGLint name) {
    ensure_real();
    if (!g_eglQueryString) g_eglQueryString = (ngg_fn_eglQueryString)ngg_real_sym("eglQueryString");
    if (!g_eglQueryString) return (const char *)0;
    return g_eglQueryString(dpy, name);
}

typedef EGLBoolean (*ngg_fn_eglQuerySurface)(EGLDisplay dpy, EGLSurface surface, EGLint attribute, EGLint *value);
static ngg_fn_eglQuerySurface g_eglQuerySurface = NULL;
NGG_PUBLIC EGLBoolean eglQuerySurface(EGLDisplay dpy, EGLSurface surface, EGLint attribute, EGLint *value) {
    ensure_real();
    if (!g_eglQuerySurface) g_eglQuerySurface = (ngg_fn_eglQuerySurface)ngg_real_sym("eglQuerySurface");
    if (!g_eglQuerySurface) return (EGLBoolean)0;
    return g_eglQuerySurface(dpy, surface, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglTerminate)(EGLDisplay dpy);
static ngg_fn_eglTerminate g_eglTerminate = NULL;
NGG_PUBLIC EGLBoolean eglTerminate(EGLDisplay dpy) {
    ensure_real();
    if (!g_eglTerminate) g_eglTerminate = (ngg_fn_eglTerminate)ngg_real_sym("eglTerminate");
    if (!g_eglTerminate) return (EGLBoolean)0;
    return g_eglTerminate(dpy);
}

typedef EGLBoolean (*ngg_fn_eglWaitGL)(void);
static ngg_fn_eglWaitGL g_eglWaitGL = NULL;
NGG_PUBLIC EGLBoolean eglWaitGL(void) {
    ensure_real();
    if (!g_eglWaitGL) g_eglWaitGL = (ngg_fn_eglWaitGL)ngg_real_sym("eglWaitGL");
    if (!g_eglWaitGL) return (EGLBoolean)0;
    return g_eglWaitGL();
}

typedef EGLBoolean (*ngg_fn_eglWaitNative)(EGLint engine);
static ngg_fn_eglWaitNative g_eglWaitNative = NULL;
NGG_PUBLIC EGLBoolean eglWaitNative(EGLint engine) {
    ensure_real();
    if (!g_eglWaitNative) g_eglWaitNative = (ngg_fn_eglWaitNative)ngg_real_sym("eglWaitNative");
    if (!g_eglWaitNative) return (EGLBoolean)0;
    return g_eglWaitNative(engine);
}

typedef EGLBoolean (*ngg_fn_eglBindTexImage)(EGLDisplay dpy, EGLSurface surface, EGLint buffer);
static ngg_fn_eglBindTexImage g_eglBindTexImage = NULL;
NGG_PUBLIC EGLBoolean eglBindTexImage(EGLDisplay dpy, EGLSurface surface, EGLint buffer) {
    ensure_real();
    if (!g_eglBindTexImage) g_eglBindTexImage = (ngg_fn_eglBindTexImage)ngg_real_sym("eglBindTexImage");
    if (!g_eglBindTexImage) return (EGLBoolean)0;
    return g_eglBindTexImage(dpy, surface, buffer);
}

typedef EGLBoolean (*ngg_fn_eglReleaseTexImage)(EGLDisplay dpy, EGLSurface surface, EGLint buffer);
static ngg_fn_eglReleaseTexImage g_eglReleaseTexImage = NULL;
NGG_PUBLIC EGLBoolean eglReleaseTexImage(EGLDisplay dpy, EGLSurface surface, EGLint buffer) {
    ensure_real();
    if (!g_eglReleaseTexImage) g_eglReleaseTexImage = (ngg_fn_eglReleaseTexImage)ngg_real_sym("eglReleaseTexImage");
    if (!g_eglReleaseTexImage) return (EGLBoolean)0;
    return g_eglReleaseTexImage(dpy, surface, buffer);
}

typedef EGLBoolean (*ngg_fn_eglSurfaceAttrib)(EGLDisplay dpy, EGLSurface surface, EGLint attribute, EGLint value);
static ngg_fn_eglSurfaceAttrib g_eglSurfaceAttrib = NULL;
NGG_PUBLIC EGLBoolean eglSurfaceAttrib(EGLDisplay dpy, EGLSurface surface, EGLint attribute, EGLint value) {
    ensure_real();
    if (!g_eglSurfaceAttrib) g_eglSurfaceAttrib = (ngg_fn_eglSurfaceAttrib)ngg_real_sym("eglSurfaceAttrib");
    if (!g_eglSurfaceAttrib) return (EGLBoolean)0;
    return g_eglSurfaceAttrib(dpy, surface, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglSwapInterval)(EGLDisplay dpy, EGLint interval);
static ngg_fn_eglSwapInterval g_eglSwapInterval = NULL;
NGG_PUBLIC EGLBoolean eglSwapInterval(EGLDisplay dpy, EGLint interval) {
    ensure_real();
    if (!g_eglSwapInterval) g_eglSwapInterval = (ngg_fn_eglSwapInterval)ngg_real_sym("eglSwapInterval");
    if (!g_eglSwapInterval) return (EGLBoolean)0;
    return g_eglSwapInterval(dpy, interval);
}

typedef EGLBoolean (*ngg_fn_eglBindAPI)(EGLenum api);
static ngg_fn_eglBindAPI g_eglBindAPI = NULL;
NGG_PUBLIC EGLBoolean eglBindAPI(EGLenum api) {
    ensure_real();
    if (!g_eglBindAPI) g_eglBindAPI = (ngg_fn_eglBindAPI)ngg_real_sym("eglBindAPI");
    if (!g_eglBindAPI) return (EGLBoolean)0;
    return g_eglBindAPI(api);
}

typedef EGLenum (*ngg_fn_eglQueryAPI)(void);
static ngg_fn_eglQueryAPI g_eglQueryAPI = NULL;
NGG_PUBLIC EGLenum eglQueryAPI(void) {
    ensure_real();
    if (!g_eglQueryAPI) g_eglQueryAPI = (ngg_fn_eglQueryAPI)ngg_real_sym("eglQueryAPI");
    if (!g_eglQueryAPI) return (EGLenum)0;
    return g_eglQueryAPI();
}

typedef EGLSurface (*ngg_fn_eglCreatePbufferFromClientBuffer)(EGLDisplay dpy, EGLenum buftype, EGLClientBuffer buffer, EGLConfig config, const EGLint *attrib_list);
static ngg_fn_eglCreatePbufferFromClientBuffer g_eglCreatePbufferFromClientBuffer = NULL;
NGG_PUBLIC EGLSurface eglCreatePbufferFromClientBuffer(EGLDisplay dpy, EGLenum buftype, EGLClientBuffer buffer, EGLConfig config, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreatePbufferFromClientBuffer) g_eglCreatePbufferFromClientBuffer = (ngg_fn_eglCreatePbufferFromClientBuffer)ngg_real_sym("eglCreatePbufferFromClientBuffer");
    if (!g_eglCreatePbufferFromClientBuffer) return (EGLSurface)0;
    return g_eglCreatePbufferFromClientBuffer(dpy, buftype, buffer, config, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglReleaseThread)(void);
static ngg_fn_eglReleaseThread g_eglReleaseThread = NULL;
NGG_PUBLIC EGLBoolean eglReleaseThread(void) {
    ensure_real();
    if (!g_eglReleaseThread) g_eglReleaseThread = (ngg_fn_eglReleaseThread)ngg_real_sym("eglReleaseThread");
    if (!g_eglReleaseThread) return (EGLBoolean)0;
    return g_eglReleaseThread();
}

typedef EGLBoolean (*ngg_fn_eglWaitClient)(void);
static ngg_fn_eglWaitClient g_eglWaitClient = NULL;
NGG_PUBLIC EGLBoolean eglWaitClient(void) {
    ensure_real();
    if (!g_eglWaitClient) g_eglWaitClient = (ngg_fn_eglWaitClient)ngg_real_sym("eglWaitClient");
    if (!g_eglWaitClient) return (EGLBoolean)0;
    return g_eglWaitClient();
}

typedef EGLContext (*ngg_fn_eglGetCurrentContext)(void);
static ngg_fn_eglGetCurrentContext g_eglGetCurrentContext = NULL;
NGG_PUBLIC EGLContext eglGetCurrentContext(void) {
    ensure_real();
    if (!g_eglGetCurrentContext) g_eglGetCurrentContext = (ngg_fn_eglGetCurrentContext)ngg_real_sym("eglGetCurrentContext");
    if (!g_eglGetCurrentContext) return (EGLContext)0;
    return g_eglGetCurrentContext();
}

typedef EGLSync (*ngg_fn_eglCreateSync)(EGLDisplay dpy, EGLenum type, const EGLAttrib *attrib_list);
static ngg_fn_eglCreateSync g_eglCreateSync = NULL;
NGG_PUBLIC EGLSync eglCreateSync(EGLDisplay dpy, EGLenum type, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglCreateSync) g_eglCreateSync = (ngg_fn_eglCreateSync)ngg_real_sym("eglCreateSync");
    if (!g_eglCreateSync) return (EGLSync)0;
    return g_eglCreateSync(dpy, type, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglDestroySync)(EGLDisplay dpy, EGLSync sync);
static ngg_fn_eglDestroySync g_eglDestroySync = NULL;
NGG_PUBLIC EGLBoolean eglDestroySync(EGLDisplay dpy, EGLSync sync) {
    ensure_real();
    if (!g_eglDestroySync) g_eglDestroySync = (ngg_fn_eglDestroySync)ngg_real_sym("eglDestroySync");
    if (!g_eglDestroySync) return (EGLBoolean)0;
    return g_eglDestroySync(dpy, sync);
}

typedef EGLint (*ngg_fn_eglClientWaitSync)(EGLDisplay dpy, EGLSync sync, EGLint flags, EGLTime timeout);
static ngg_fn_eglClientWaitSync g_eglClientWaitSync = NULL;
NGG_PUBLIC EGLint eglClientWaitSync(EGLDisplay dpy, EGLSync sync, EGLint flags, EGLTime timeout) {
    ensure_real();
    if (!g_eglClientWaitSync) g_eglClientWaitSync = (ngg_fn_eglClientWaitSync)ngg_real_sym("eglClientWaitSync");
    if (!g_eglClientWaitSync) return (EGLint)0;
    return g_eglClientWaitSync(dpy, sync, flags, timeout);
}

typedef EGLBoolean (*ngg_fn_eglGetSyncAttrib)(EGLDisplay dpy, EGLSync sync, EGLint attribute, EGLAttrib *value);
static ngg_fn_eglGetSyncAttrib g_eglGetSyncAttrib = NULL;
NGG_PUBLIC EGLBoolean eglGetSyncAttrib(EGLDisplay dpy, EGLSync sync, EGLint attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglGetSyncAttrib) g_eglGetSyncAttrib = (ngg_fn_eglGetSyncAttrib)ngg_real_sym("eglGetSyncAttrib");
    if (!g_eglGetSyncAttrib) return (EGLBoolean)0;
    return g_eglGetSyncAttrib(dpy, sync, attribute, value);
}

typedef EGLImage (*ngg_fn_eglCreateImage)(EGLDisplay dpy, EGLContext ctx, EGLenum target, EGLClientBuffer buffer, const EGLAttrib *attrib_list);
static ngg_fn_eglCreateImage g_eglCreateImage = NULL;
NGG_PUBLIC EGLImage eglCreateImage(EGLDisplay dpy, EGLContext ctx, EGLenum target, EGLClientBuffer buffer, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglCreateImage) g_eglCreateImage = (ngg_fn_eglCreateImage)ngg_real_sym("eglCreateImage");
    if (!g_eglCreateImage) return (EGLImage)0;
    return g_eglCreateImage(dpy, ctx, target, buffer, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglDestroyImage)(EGLDisplay dpy, EGLImage image);
static ngg_fn_eglDestroyImage g_eglDestroyImage = NULL;
NGG_PUBLIC EGLBoolean eglDestroyImage(EGLDisplay dpy, EGLImage image) {
    ensure_real();
    if (!g_eglDestroyImage) g_eglDestroyImage = (ngg_fn_eglDestroyImage)ngg_real_sym("eglDestroyImage");
    if (!g_eglDestroyImage) return (EGLBoolean)0;
    return g_eglDestroyImage(dpy, image);
}

typedef EGLDisplay (*ngg_fn_eglGetPlatformDisplay)(EGLenum platform, void *native_display, const EGLAttrib *attrib_list);
static ngg_fn_eglGetPlatformDisplay g_eglGetPlatformDisplay = NULL;
NGG_PUBLIC EGLDisplay eglGetPlatformDisplay(EGLenum platform, void *native_display, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglGetPlatformDisplay) g_eglGetPlatformDisplay = (ngg_fn_eglGetPlatformDisplay)ngg_real_sym("eglGetPlatformDisplay");
    if (!g_eglGetPlatformDisplay) return (EGLDisplay)0;
    return g_eglGetPlatformDisplay(platform, native_display, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreatePlatformWindowSurface)(EGLDisplay dpy, EGLConfig config, void *native_window, const EGLAttrib *attrib_list);
static ngg_fn_eglCreatePlatformWindowSurface g_eglCreatePlatformWindowSurface = NULL;
NGG_PUBLIC EGLSurface eglCreatePlatformWindowSurface(EGLDisplay dpy, EGLConfig config, void *native_window, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglCreatePlatformWindowSurface) g_eglCreatePlatformWindowSurface = (ngg_fn_eglCreatePlatformWindowSurface)ngg_real_sym("eglCreatePlatformWindowSurface");
    if (!g_eglCreatePlatformWindowSurface) return (EGLSurface)0;
    return g_eglCreatePlatformWindowSurface(dpy, config, native_window, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreatePlatformPixmapSurface)(EGLDisplay dpy, EGLConfig config, void *native_pixmap, const EGLAttrib *attrib_list);
static ngg_fn_eglCreatePlatformPixmapSurface g_eglCreatePlatformPixmapSurface = NULL;
NGG_PUBLIC EGLSurface eglCreatePlatformPixmapSurface(EGLDisplay dpy, EGLConfig config, void *native_pixmap, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglCreatePlatformPixmapSurface) g_eglCreatePlatformPixmapSurface = (ngg_fn_eglCreatePlatformPixmapSurface)ngg_real_sym("eglCreatePlatformPixmapSurface");
    if (!g_eglCreatePlatformPixmapSurface) return (EGLSurface)0;
    return g_eglCreatePlatformPixmapSurface(dpy, config, native_pixmap, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglWaitSync)(EGLDisplay dpy, EGLSync sync, EGLint flags);
static ngg_fn_eglWaitSync g_eglWaitSync = NULL;
NGG_PUBLIC EGLBoolean eglWaitSync(EGLDisplay dpy, EGLSync sync, EGLint flags) {
    ensure_real();
    if (!g_eglWaitSync) g_eglWaitSync = (ngg_fn_eglWaitSync)ngg_real_sym("eglWaitSync");
    if (!g_eglWaitSync) return (EGLBoolean)0;
    return g_eglWaitSync(dpy, sync, flags);
}

typedef EGLSyncKHR (*ngg_fn_eglCreateSync64KHR)(EGLDisplay dpy, EGLenum type, const EGLAttribKHR *attrib_list);
static ngg_fn_eglCreateSync64KHR g_eglCreateSync64KHR = NULL;
NGG_PUBLIC EGLSyncKHR eglCreateSync64KHR(EGLDisplay dpy, EGLenum type, const EGLAttribKHR *attrib_list) {
    ensure_real();
    if (!g_eglCreateSync64KHR) g_eglCreateSync64KHR = (ngg_fn_eglCreateSync64KHR)ngg_real_sym("eglCreateSync64KHR");
    if (!g_eglCreateSync64KHR) return (EGLSyncKHR)0;
    return g_eglCreateSync64KHR(dpy, type, attrib_list);
}

typedef EGLint (*ngg_fn_eglDebugMessageControlKHR)(EGLDEBUGPROCKHR callback, const EGLAttrib *attrib_list);
static ngg_fn_eglDebugMessageControlKHR g_eglDebugMessageControlKHR = NULL;
NGG_PUBLIC EGLint eglDebugMessageControlKHR(EGLDEBUGPROCKHR callback, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglDebugMessageControlKHR) g_eglDebugMessageControlKHR = (ngg_fn_eglDebugMessageControlKHR)ngg_real_sym("eglDebugMessageControlKHR");
    if (!g_eglDebugMessageControlKHR) return (EGLint)0;
    return g_eglDebugMessageControlKHR(callback, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglQueryDebugKHR)(EGLint attribute, EGLAttrib *value);
static ngg_fn_eglQueryDebugKHR g_eglQueryDebugKHR = NULL;
NGG_PUBLIC EGLBoolean eglQueryDebugKHR(EGLint attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryDebugKHR) g_eglQueryDebugKHR = (ngg_fn_eglQueryDebugKHR)ngg_real_sym("eglQueryDebugKHR");
    if (!g_eglQueryDebugKHR) return (EGLBoolean)0;
    return g_eglQueryDebugKHR(attribute, value);
}

typedef EGLint (*ngg_fn_eglLabelObjectKHR)(EGLDisplay display, EGLenum objectType, EGLObjectKHR object, EGLLabelKHR label);
static ngg_fn_eglLabelObjectKHR g_eglLabelObjectKHR = NULL;
NGG_PUBLIC EGLint eglLabelObjectKHR(EGLDisplay display, EGLenum objectType, EGLObjectKHR object, EGLLabelKHR label) {
    ensure_real();
    if (!g_eglLabelObjectKHR) g_eglLabelObjectKHR = (ngg_fn_eglLabelObjectKHR)ngg_real_sym("eglLabelObjectKHR");
    if (!g_eglLabelObjectKHR) return (EGLint)0;
    return g_eglLabelObjectKHR(display, objectType, object, label);
}

typedef EGLBoolean (*ngg_fn_eglQueryDisplayAttribKHR)(EGLDisplay dpy, EGLint name, EGLAttrib *value);
static ngg_fn_eglQueryDisplayAttribKHR g_eglQueryDisplayAttribKHR = NULL;
NGG_PUBLIC EGLBoolean eglQueryDisplayAttribKHR(EGLDisplay dpy, EGLint name, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryDisplayAttribKHR) g_eglQueryDisplayAttribKHR = (ngg_fn_eglQueryDisplayAttribKHR)ngg_real_sym("eglQueryDisplayAttribKHR");
    if (!g_eglQueryDisplayAttribKHR) return (EGLBoolean)0;
    return g_eglQueryDisplayAttribKHR(dpy, name, value);
}

typedef EGLSyncKHR (*ngg_fn_eglCreateSyncKHR)(EGLDisplay dpy, EGLenum type, const EGLint *attrib_list);
static ngg_fn_eglCreateSyncKHR g_eglCreateSyncKHR = NULL;
NGG_PUBLIC EGLSyncKHR eglCreateSyncKHR(EGLDisplay dpy, EGLenum type, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateSyncKHR) g_eglCreateSyncKHR = (ngg_fn_eglCreateSyncKHR)ngg_real_sym("eglCreateSyncKHR");
    if (!g_eglCreateSyncKHR) return (EGLSyncKHR)0;
    return g_eglCreateSyncKHR(dpy, type, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglDestroySyncKHR)(EGLDisplay dpy, EGLSyncKHR sync);
static ngg_fn_eglDestroySyncKHR g_eglDestroySyncKHR = NULL;
NGG_PUBLIC EGLBoolean eglDestroySyncKHR(EGLDisplay dpy, EGLSyncKHR sync) {
    ensure_real();
    if (!g_eglDestroySyncKHR) g_eglDestroySyncKHR = (ngg_fn_eglDestroySyncKHR)ngg_real_sym("eglDestroySyncKHR");
    if (!g_eglDestroySyncKHR) return (EGLBoolean)0;
    return g_eglDestroySyncKHR(dpy, sync);
}

typedef EGLint (*ngg_fn_eglClientWaitSyncKHR)(EGLDisplay dpy, EGLSyncKHR sync, EGLint flags, EGLTimeKHR timeout);
static ngg_fn_eglClientWaitSyncKHR g_eglClientWaitSyncKHR = NULL;
NGG_PUBLIC EGLint eglClientWaitSyncKHR(EGLDisplay dpy, EGLSyncKHR sync, EGLint flags, EGLTimeKHR timeout) {
    ensure_real();
    if (!g_eglClientWaitSyncKHR) g_eglClientWaitSyncKHR = (ngg_fn_eglClientWaitSyncKHR)ngg_real_sym("eglClientWaitSyncKHR");
    if (!g_eglClientWaitSyncKHR) return (EGLint)0;
    return g_eglClientWaitSyncKHR(dpy, sync, flags, timeout);
}

typedef EGLBoolean (*ngg_fn_eglGetSyncAttribKHR)(EGLDisplay dpy, EGLSyncKHR sync, EGLint attribute, EGLint *value);
static ngg_fn_eglGetSyncAttribKHR g_eglGetSyncAttribKHR = NULL;
NGG_PUBLIC EGLBoolean eglGetSyncAttribKHR(EGLDisplay dpy, EGLSyncKHR sync, EGLint attribute, EGLint *value) {
    ensure_real();
    if (!g_eglGetSyncAttribKHR) g_eglGetSyncAttribKHR = (ngg_fn_eglGetSyncAttribKHR)ngg_real_sym("eglGetSyncAttribKHR");
    if (!g_eglGetSyncAttribKHR) return (EGLBoolean)0;
    return g_eglGetSyncAttribKHR(dpy, sync, attribute, value);
}

typedef EGLImageKHR (*ngg_fn_eglCreateImageKHR)(EGLDisplay dpy, EGLContext ctx, EGLenum target, EGLClientBuffer buffer, const EGLint *attrib_list);
static ngg_fn_eglCreateImageKHR g_eglCreateImageKHR = NULL;
NGG_PUBLIC EGLImageKHR eglCreateImageKHR(EGLDisplay dpy, EGLContext ctx, EGLenum target, EGLClientBuffer buffer, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateImageKHR) g_eglCreateImageKHR = (ngg_fn_eglCreateImageKHR)ngg_real_sym("eglCreateImageKHR");
    if (!g_eglCreateImageKHR) return (EGLImageKHR)0;
    return g_eglCreateImageKHR(dpy, ctx, target, buffer, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglDestroyImageKHR)(EGLDisplay dpy, EGLImageKHR image);
static ngg_fn_eglDestroyImageKHR g_eglDestroyImageKHR = NULL;
NGG_PUBLIC EGLBoolean eglDestroyImageKHR(EGLDisplay dpy, EGLImageKHR image) {
    ensure_real();
    if (!g_eglDestroyImageKHR) g_eglDestroyImageKHR = (ngg_fn_eglDestroyImageKHR)ngg_real_sym("eglDestroyImageKHR");
    if (!g_eglDestroyImageKHR) return (EGLBoolean)0;
    return g_eglDestroyImageKHR(dpy, image);
}

typedef EGLBoolean (*ngg_fn_eglLockSurfaceKHR)(EGLDisplay dpy, EGLSurface surface, const EGLint *attrib_list);
static ngg_fn_eglLockSurfaceKHR g_eglLockSurfaceKHR = NULL;
NGG_PUBLIC EGLBoolean eglLockSurfaceKHR(EGLDisplay dpy, EGLSurface surface, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglLockSurfaceKHR) g_eglLockSurfaceKHR = (ngg_fn_eglLockSurfaceKHR)ngg_real_sym("eglLockSurfaceKHR");
    if (!g_eglLockSurfaceKHR) return (EGLBoolean)0;
    return g_eglLockSurfaceKHR(dpy, surface, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglUnlockSurfaceKHR)(EGLDisplay dpy, EGLSurface surface);
static ngg_fn_eglUnlockSurfaceKHR g_eglUnlockSurfaceKHR = NULL;
NGG_PUBLIC EGLBoolean eglUnlockSurfaceKHR(EGLDisplay dpy, EGLSurface surface) {
    ensure_real();
    if (!g_eglUnlockSurfaceKHR) g_eglUnlockSurfaceKHR = (ngg_fn_eglUnlockSurfaceKHR)ngg_real_sym("eglUnlockSurfaceKHR");
    if (!g_eglUnlockSurfaceKHR) return (EGLBoolean)0;
    return g_eglUnlockSurfaceKHR(dpy, surface);
}

typedef EGLBoolean (*ngg_fn_eglQuerySurface64KHR)(EGLDisplay dpy, EGLSurface surface, EGLint attribute, EGLAttribKHR *value);
static ngg_fn_eglQuerySurface64KHR g_eglQuerySurface64KHR = NULL;
NGG_PUBLIC EGLBoolean eglQuerySurface64KHR(EGLDisplay dpy, EGLSurface surface, EGLint attribute, EGLAttribKHR *value) {
    ensure_real();
    if (!g_eglQuerySurface64KHR) g_eglQuerySurface64KHR = (ngg_fn_eglQuerySurface64KHR)ngg_real_sym("eglQuerySurface64KHR");
    if (!g_eglQuerySurface64KHR) return (EGLBoolean)0;
    return g_eglQuerySurface64KHR(dpy, surface, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglSetDamageRegionKHR)(EGLDisplay dpy, EGLSurface surface, EGLint *rects, EGLint n_rects);
static ngg_fn_eglSetDamageRegionKHR g_eglSetDamageRegionKHR = NULL;
NGG_PUBLIC EGLBoolean eglSetDamageRegionKHR(EGLDisplay dpy, EGLSurface surface, EGLint *rects, EGLint n_rects) {
    ensure_real();
    if (!g_eglSetDamageRegionKHR) g_eglSetDamageRegionKHR = (ngg_fn_eglSetDamageRegionKHR)ngg_real_sym("eglSetDamageRegionKHR");
    if (!g_eglSetDamageRegionKHR) return (EGLBoolean)0;
    return g_eglSetDamageRegionKHR(dpy, surface, rects, n_rects);
}

typedef EGLBoolean (*ngg_fn_eglSignalSyncKHR)(EGLDisplay dpy, EGLSyncKHR sync, EGLenum mode);
static ngg_fn_eglSignalSyncKHR g_eglSignalSyncKHR = NULL;
NGG_PUBLIC EGLBoolean eglSignalSyncKHR(EGLDisplay dpy, EGLSyncKHR sync, EGLenum mode) {
    ensure_real();
    if (!g_eglSignalSyncKHR) g_eglSignalSyncKHR = (ngg_fn_eglSignalSyncKHR)ngg_real_sym("eglSignalSyncKHR");
    if (!g_eglSignalSyncKHR) return (EGLBoolean)0;
    return g_eglSignalSyncKHR(dpy, sync, mode);
}

typedef EGLStreamKHR (*ngg_fn_eglCreateStreamKHR)(EGLDisplay dpy, const EGLint *attrib_list);
static ngg_fn_eglCreateStreamKHR g_eglCreateStreamKHR = NULL;
NGG_PUBLIC EGLStreamKHR eglCreateStreamKHR(EGLDisplay dpy, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateStreamKHR) g_eglCreateStreamKHR = (ngg_fn_eglCreateStreamKHR)ngg_real_sym("eglCreateStreamKHR");
    if (!g_eglCreateStreamKHR) return (EGLStreamKHR)0;
    return g_eglCreateStreamKHR(dpy, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglDestroyStreamKHR)(EGLDisplay dpy, EGLStreamKHR stream);
static ngg_fn_eglDestroyStreamKHR g_eglDestroyStreamKHR = NULL;
NGG_PUBLIC EGLBoolean eglDestroyStreamKHR(EGLDisplay dpy, EGLStreamKHR stream) {
    ensure_real();
    if (!g_eglDestroyStreamKHR) g_eglDestroyStreamKHR = (ngg_fn_eglDestroyStreamKHR)ngg_real_sym("eglDestroyStreamKHR");
    if (!g_eglDestroyStreamKHR) return (EGLBoolean)0;
    return g_eglDestroyStreamKHR(dpy, stream);
}

typedef EGLBoolean (*ngg_fn_eglStreamAttribKHR)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLint value);
static ngg_fn_eglStreamAttribKHR g_eglStreamAttribKHR = NULL;
NGG_PUBLIC EGLBoolean eglStreamAttribKHR(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLint value) {
    ensure_real();
    if (!g_eglStreamAttribKHR) g_eglStreamAttribKHR = (ngg_fn_eglStreamAttribKHR)ngg_real_sym("eglStreamAttribKHR");
    if (!g_eglStreamAttribKHR) return (EGLBoolean)0;
    return g_eglStreamAttribKHR(dpy, stream, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglQueryStreamKHR)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLint *value);
static ngg_fn_eglQueryStreamKHR g_eglQueryStreamKHR = NULL;
NGG_PUBLIC EGLBoolean eglQueryStreamKHR(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLint *value) {
    ensure_real();
    if (!g_eglQueryStreamKHR) g_eglQueryStreamKHR = (ngg_fn_eglQueryStreamKHR)ngg_real_sym("eglQueryStreamKHR");
    if (!g_eglQueryStreamKHR) return (EGLBoolean)0;
    return g_eglQueryStreamKHR(dpy, stream, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglQueryStreamu64KHR)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLuint64KHR *value);
static ngg_fn_eglQueryStreamu64KHR g_eglQueryStreamu64KHR = NULL;
NGG_PUBLIC EGLBoolean eglQueryStreamu64KHR(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLuint64KHR *value) {
    ensure_real();
    if (!g_eglQueryStreamu64KHR) g_eglQueryStreamu64KHR = (ngg_fn_eglQueryStreamu64KHR)ngg_real_sym("eglQueryStreamu64KHR");
    if (!g_eglQueryStreamu64KHR) return (EGLBoolean)0;
    return g_eglQueryStreamu64KHR(dpy, stream, attribute, value);
}

typedef EGLStreamKHR (*ngg_fn_eglCreateStreamAttribKHR)(EGLDisplay dpy, const EGLAttrib *attrib_list);
static ngg_fn_eglCreateStreamAttribKHR g_eglCreateStreamAttribKHR = NULL;
NGG_PUBLIC EGLStreamKHR eglCreateStreamAttribKHR(EGLDisplay dpy, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglCreateStreamAttribKHR) g_eglCreateStreamAttribKHR = (ngg_fn_eglCreateStreamAttribKHR)ngg_real_sym("eglCreateStreamAttribKHR");
    if (!g_eglCreateStreamAttribKHR) return (EGLStreamKHR)0;
    return g_eglCreateStreamAttribKHR(dpy, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglSetStreamAttribKHR)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLAttrib value);
static ngg_fn_eglSetStreamAttribKHR g_eglSetStreamAttribKHR = NULL;
NGG_PUBLIC EGLBoolean eglSetStreamAttribKHR(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLAttrib value) {
    ensure_real();
    if (!g_eglSetStreamAttribKHR) g_eglSetStreamAttribKHR = (ngg_fn_eglSetStreamAttribKHR)ngg_real_sym("eglSetStreamAttribKHR");
    if (!g_eglSetStreamAttribKHR) return (EGLBoolean)0;
    return g_eglSetStreamAttribKHR(dpy, stream, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglQueryStreamAttribKHR)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLAttrib *value);
static ngg_fn_eglQueryStreamAttribKHR g_eglQueryStreamAttribKHR = NULL;
NGG_PUBLIC EGLBoolean eglQueryStreamAttribKHR(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryStreamAttribKHR) g_eglQueryStreamAttribKHR = (ngg_fn_eglQueryStreamAttribKHR)ngg_real_sym("eglQueryStreamAttribKHR");
    if (!g_eglQueryStreamAttribKHR) return (EGLBoolean)0;
    return g_eglQueryStreamAttribKHR(dpy, stream, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglStreamConsumerAcquireAttribKHR)(EGLDisplay dpy, EGLStreamKHR stream, const EGLAttrib *attrib_list);
static ngg_fn_eglStreamConsumerAcquireAttribKHR g_eglStreamConsumerAcquireAttribKHR = NULL;
NGG_PUBLIC EGLBoolean eglStreamConsumerAcquireAttribKHR(EGLDisplay dpy, EGLStreamKHR stream, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglStreamConsumerAcquireAttribKHR) g_eglStreamConsumerAcquireAttribKHR = (ngg_fn_eglStreamConsumerAcquireAttribKHR)ngg_real_sym("eglStreamConsumerAcquireAttribKHR");
    if (!g_eglStreamConsumerAcquireAttribKHR) return (EGLBoolean)0;
    return g_eglStreamConsumerAcquireAttribKHR(dpy, stream, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglStreamConsumerReleaseAttribKHR)(EGLDisplay dpy, EGLStreamKHR stream, const EGLAttrib *attrib_list);
static ngg_fn_eglStreamConsumerReleaseAttribKHR g_eglStreamConsumerReleaseAttribKHR = NULL;
NGG_PUBLIC EGLBoolean eglStreamConsumerReleaseAttribKHR(EGLDisplay dpy, EGLStreamKHR stream, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglStreamConsumerReleaseAttribKHR) g_eglStreamConsumerReleaseAttribKHR = (ngg_fn_eglStreamConsumerReleaseAttribKHR)ngg_real_sym("eglStreamConsumerReleaseAttribKHR");
    if (!g_eglStreamConsumerReleaseAttribKHR) return (EGLBoolean)0;
    return g_eglStreamConsumerReleaseAttribKHR(dpy, stream, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglStreamConsumerGLTextureExternalKHR)(EGLDisplay dpy, EGLStreamKHR stream);
static ngg_fn_eglStreamConsumerGLTextureExternalKHR g_eglStreamConsumerGLTextureExternalKHR = NULL;
NGG_PUBLIC EGLBoolean eglStreamConsumerGLTextureExternalKHR(EGLDisplay dpy, EGLStreamKHR stream) {
    ensure_real();
    if (!g_eglStreamConsumerGLTextureExternalKHR) g_eglStreamConsumerGLTextureExternalKHR = (ngg_fn_eglStreamConsumerGLTextureExternalKHR)ngg_real_sym("eglStreamConsumerGLTextureExternalKHR");
    if (!g_eglStreamConsumerGLTextureExternalKHR) return (EGLBoolean)0;
    return g_eglStreamConsumerGLTextureExternalKHR(dpy, stream);
}

typedef EGLBoolean (*ngg_fn_eglStreamConsumerAcquireKHR)(EGLDisplay dpy, EGLStreamKHR stream);
static ngg_fn_eglStreamConsumerAcquireKHR g_eglStreamConsumerAcquireKHR = NULL;
NGG_PUBLIC EGLBoolean eglStreamConsumerAcquireKHR(EGLDisplay dpy, EGLStreamKHR stream) {
    ensure_real();
    if (!g_eglStreamConsumerAcquireKHR) g_eglStreamConsumerAcquireKHR = (ngg_fn_eglStreamConsumerAcquireKHR)ngg_real_sym("eglStreamConsumerAcquireKHR");
    if (!g_eglStreamConsumerAcquireKHR) return (EGLBoolean)0;
    return g_eglStreamConsumerAcquireKHR(dpy, stream);
}

typedef EGLBoolean (*ngg_fn_eglStreamConsumerReleaseKHR)(EGLDisplay dpy, EGLStreamKHR stream);
static ngg_fn_eglStreamConsumerReleaseKHR g_eglStreamConsumerReleaseKHR = NULL;
NGG_PUBLIC EGLBoolean eglStreamConsumerReleaseKHR(EGLDisplay dpy, EGLStreamKHR stream) {
    ensure_real();
    if (!g_eglStreamConsumerReleaseKHR) g_eglStreamConsumerReleaseKHR = (ngg_fn_eglStreamConsumerReleaseKHR)ngg_real_sym("eglStreamConsumerReleaseKHR");
    if (!g_eglStreamConsumerReleaseKHR) return (EGLBoolean)0;
    return g_eglStreamConsumerReleaseKHR(dpy, stream);
}

typedef EGLNativeFileDescriptorKHR (*ngg_fn_eglGetStreamFileDescriptorKHR)(EGLDisplay dpy, EGLStreamKHR stream);
static ngg_fn_eglGetStreamFileDescriptorKHR g_eglGetStreamFileDescriptorKHR = NULL;
NGG_PUBLIC EGLNativeFileDescriptorKHR eglGetStreamFileDescriptorKHR(EGLDisplay dpy, EGLStreamKHR stream) {
    ensure_real();
    if (!g_eglGetStreamFileDescriptorKHR) g_eglGetStreamFileDescriptorKHR = (ngg_fn_eglGetStreamFileDescriptorKHR)ngg_real_sym("eglGetStreamFileDescriptorKHR");
    if (!g_eglGetStreamFileDescriptorKHR) return (EGLNativeFileDescriptorKHR)0;
    return g_eglGetStreamFileDescriptorKHR(dpy, stream);
}

typedef EGLStreamKHR (*ngg_fn_eglCreateStreamFromFileDescriptorKHR)(EGLDisplay dpy, EGLNativeFileDescriptorKHR file_descriptor);
static ngg_fn_eglCreateStreamFromFileDescriptorKHR g_eglCreateStreamFromFileDescriptorKHR = NULL;
NGG_PUBLIC EGLStreamKHR eglCreateStreamFromFileDescriptorKHR(EGLDisplay dpy, EGLNativeFileDescriptorKHR file_descriptor) {
    ensure_real();
    if (!g_eglCreateStreamFromFileDescriptorKHR) g_eglCreateStreamFromFileDescriptorKHR = (ngg_fn_eglCreateStreamFromFileDescriptorKHR)ngg_real_sym("eglCreateStreamFromFileDescriptorKHR");
    if (!g_eglCreateStreamFromFileDescriptorKHR) return (EGLStreamKHR)0;
    return g_eglCreateStreamFromFileDescriptorKHR(dpy, file_descriptor);
}

typedef EGLBoolean (*ngg_fn_eglQueryStreamTimeKHR)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLTimeKHR *value);
static ngg_fn_eglQueryStreamTimeKHR g_eglQueryStreamTimeKHR = NULL;
NGG_PUBLIC EGLBoolean eglQueryStreamTimeKHR(EGLDisplay dpy, EGLStreamKHR stream, EGLenum attribute, EGLTimeKHR *value) {
    ensure_real();
    if (!g_eglQueryStreamTimeKHR) g_eglQueryStreamTimeKHR = (ngg_fn_eglQueryStreamTimeKHR)ngg_real_sym("eglQueryStreamTimeKHR");
    if (!g_eglQueryStreamTimeKHR) return (EGLBoolean)0;
    return g_eglQueryStreamTimeKHR(dpy, stream, attribute, value);
}

typedef EGLSurface (*ngg_fn_eglCreateStreamProducerSurfaceKHR)(EGLDisplay dpy, EGLConfig config, EGLStreamKHR stream, const EGLint *attrib_list);
static ngg_fn_eglCreateStreamProducerSurfaceKHR g_eglCreateStreamProducerSurfaceKHR = NULL;
NGG_PUBLIC EGLSurface eglCreateStreamProducerSurfaceKHR(EGLDisplay dpy, EGLConfig config, EGLStreamKHR stream, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateStreamProducerSurfaceKHR) g_eglCreateStreamProducerSurfaceKHR = (ngg_fn_eglCreateStreamProducerSurfaceKHR)ngg_real_sym("eglCreateStreamProducerSurfaceKHR");
    if (!g_eglCreateStreamProducerSurfaceKHR) return (EGLSurface)0;
    return g_eglCreateStreamProducerSurfaceKHR(dpy, config, stream, attrib_list);
}

typedef EGLint (*ngg_fn_eglWaitSyncKHR)(EGLDisplay dpy, EGLSyncKHR sync, EGLint flags);
static ngg_fn_eglWaitSyncKHR g_eglWaitSyncKHR = NULL;
NGG_PUBLIC EGLint eglWaitSyncKHR(EGLDisplay dpy, EGLSyncKHR sync, EGLint flags) {
    ensure_real();
    if (!g_eglWaitSyncKHR) g_eglWaitSyncKHR = (ngg_fn_eglWaitSyncKHR)ngg_real_sym("eglWaitSyncKHR");
    if (!g_eglWaitSyncKHR) return (EGLint)0;
    return g_eglWaitSyncKHR(dpy, sync, flags);
}

typedef void (*ngg_fn_eglSetBlobCacheFuncsANDROID)(EGLDisplay dpy, EGLSetBlobFuncANDROID set, EGLGetBlobFuncANDROID get);
static ngg_fn_eglSetBlobCacheFuncsANDROID g_eglSetBlobCacheFuncsANDROID = NULL;
NGG_PUBLIC void eglSetBlobCacheFuncsANDROID(EGLDisplay dpy, EGLSetBlobFuncANDROID set, EGLGetBlobFuncANDROID get) {
    ensure_real();
    if (!g_eglSetBlobCacheFuncsANDROID) g_eglSetBlobCacheFuncsANDROID = (ngg_fn_eglSetBlobCacheFuncsANDROID)ngg_real_sym("eglSetBlobCacheFuncsANDROID");
    if (g_eglSetBlobCacheFuncsANDROID) g_eglSetBlobCacheFuncsANDROID(dpy, set, get);
}

typedef EGLClientBuffer (*ngg_fn_eglCreateNativeClientBufferANDROID)(const EGLint *attrib_list);
static ngg_fn_eglCreateNativeClientBufferANDROID g_eglCreateNativeClientBufferANDROID = NULL;
NGG_PUBLIC EGLClientBuffer eglCreateNativeClientBufferANDROID(const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateNativeClientBufferANDROID) g_eglCreateNativeClientBufferANDROID = (ngg_fn_eglCreateNativeClientBufferANDROID)ngg_real_sym("eglCreateNativeClientBufferANDROID");
    if (!g_eglCreateNativeClientBufferANDROID) return (EGLClientBuffer)0;
    return g_eglCreateNativeClientBufferANDROID(attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglGetCompositorTimingSupportedANDROID)(EGLDisplay dpy, EGLSurface surface, EGLint name);
static ngg_fn_eglGetCompositorTimingSupportedANDROID g_eglGetCompositorTimingSupportedANDROID = NULL;
NGG_PUBLIC EGLBoolean eglGetCompositorTimingSupportedANDROID(EGLDisplay dpy, EGLSurface surface, EGLint name) {
    ensure_real();
    if (!g_eglGetCompositorTimingSupportedANDROID) g_eglGetCompositorTimingSupportedANDROID = (ngg_fn_eglGetCompositorTimingSupportedANDROID)ngg_real_sym("eglGetCompositorTimingSupportedANDROID");
    if (!g_eglGetCompositorTimingSupportedANDROID) return (EGLBoolean)0;
    return g_eglGetCompositorTimingSupportedANDROID(dpy, surface, name);
}

typedef EGLBoolean (*ngg_fn_eglGetCompositorTimingANDROID)(EGLDisplay dpy, EGLSurface surface, EGLint numTimestamps, const EGLint *names, EGLnsecsANDROID *values);
static ngg_fn_eglGetCompositorTimingANDROID g_eglGetCompositorTimingANDROID = NULL;
NGG_PUBLIC EGLBoolean eglGetCompositorTimingANDROID(EGLDisplay dpy, EGLSurface surface, EGLint numTimestamps, const EGLint *names, EGLnsecsANDROID *values) {
    ensure_real();
    if (!g_eglGetCompositorTimingANDROID) g_eglGetCompositorTimingANDROID = (ngg_fn_eglGetCompositorTimingANDROID)ngg_real_sym("eglGetCompositorTimingANDROID");
    if (!g_eglGetCompositorTimingANDROID) return (EGLBoolean)0;
    return g_eglGetCompositorTimingANDROID(dpy, surface, numTimestamps, names, values);
}

typedef EGLBoolean (*ngg_fn_eglGetNextFrameIdANDROID)(EGLDisplay dpy, EGLSurface surface, EGLuint64KHR *frameId);
static ngg_fn_eglGetNextFrameIdANDROID g_eglGetNextFrameIdANDROID = NULL;
NGG_PUBLIC EGLBoolean eglGetNextFrameIdANDROID(EGLDisplay dpy, EGLSurface surface, EGLuint64KHR *frameId) {
    ensure_real();
    if (!g_eglGetNextFrameIdANDROID) g_eglGetNextFrameIdANDROID = (ngg_fn_eglGetNextFrameIdANDROID)ngg_real_sym("eglGetNextFrameIdANDROID");
    if (!g_eglGetNextFrameIdANDROID) return (EGLBoolean)0;
    return g_eglGetNextFrameIdANDROID(dpy, surface, frameId);
}

typedef EGLBoolean (*ngg_fn_eglGetFrameTimestampSupportedANDROID)(EGLDisplay dpy, EGLSurface surface, EGLint timestamp);
static ngg_fn_eglGetFrameTimestampSupportedANDROID g_eglGetFrameTimestampSupportedANDROID = NULL;
NGG_PUBLIC EGLBoolean eglGetFrameTimestampSupportedANDROID(EGLDisplay dpy, EGLSurface surface, EGLint timestamp) {
    ensure_real();
    if (!g_eglGetFrameTimestampSupportedANDROID) g_eglGetFrameTimestampSupportedANDROID = (ngg_fn_eglGetFrameTimestampSupportedANDROID)ngg_real_sym("eglGetFrameTimestampSupportedANDROID");
    if (!g_eglGetFrameTimestampSupportedANDROID) return (EGLBoolean)0;
    return g_eglGetFrameTimestampSupportedANDROID(dpy, surface, timestamp);
}

typedef EGLBoolean (*ngg_fn_eglGetFrameTimestampsANDROID)(EGLDisplay dpy, EGLSurface surface, EGLuint64KHR frameId, EGLint numTimestamps, const EGLint *timestamps, EGLnsecsANDROID *values);
static ngg_fn_eglGetFrameTimestampsANDROID g_eglGetFrameTimestampsANDROID = NULL;
NGG_PUBLIC EGLBoolean eglGetFrameTimestampsANDROID(EGLDisplay dpy, EGLSurface surface, EGLuint64KHR frameId, EGLint numTimestamps, const EGLint *timestamps, EGLnsecsANDROID *values) {
    ensure_real();
    if (!g_eglGetFrameTimestampsANDROID) g_eglGetFrameTimestampsANDROID = (ngg_fn_eglGetFrameTimestampsANDROID)ngg_real_sym("eglGetFrameTimestampsANDROID");
    if (!g_eglGetFrameTimestampsANDROID) return (EGLBoolean)0;
    return g_eglGetFrameTimestampsANDROID(dpy, surface, frameId, numTimestamps, timestamps, values);
}

typedef EGLClientBuffer (*ngg_fn_eglGetNativeClientBufferANDROID)(const struct AHardwareBuffer *buffer);
static ngg_fn_eglGetNativeClientBufferANDROID g_eglGetNativeClientBufferANDROID = NULL;
NGG_PUBLIC EGLClientBuffer eglGetNativeClientBufferANDROID(const struct AHardwareBuffer *buffer) {
    ensure_real();
    if (!g_eglGetNativeClientBufferANDROID) g_eglGetNativeClientBufferANDROID = (ngg_fn_eglGetNativeClientBufferANDROID)ngg_real_sym("eglGetNativeClientBufferANDROID");
    if (!g_eglGetNativeClientBufferANDROID) return (EGLClientBuffer)0;
    return g_eglGetNativeClientBufferANDROID(buffer);
}

typedef EGLint (*ngg_fn_eglDupNativeFenceFDANDROID)(EGLDisplay dpy, EGLSyncKHR sync);
static ngg_fn_eglDupNativeFenceFDANDROID g_eglDupNativeFenceFDANDROID = NULL;
NGG_PUBLIC EGLint eglDupNativeFenceFDANDROID(EGLDisplay dpy, EGLSyncKHR sync) {
    ensure_real();
    if (!g_eglDupNativeFenceFDANDROID) g_eglDupNativeFenceFDANDROID = (ngg_fn_eglDupNativeFenceFDANDROID)ngg_real_sym("eglDupNativeFenceFDANDROID");
    if (!g_eglDupNativeFenceFDANDROID) return (EGLint)0;
    return g_eglDupNativeFenceFDANDROID(dpy, sync);
}

typedef EGLBoolean (*ngg_fn_eglPresentationTimeANDROID)(EGLDisplay dpy, EGLSurface surface, EGLnsecsANDROID time);
static ngg_fn_eglPresentationTimeANDROID g_eglPresentationTimeANDROID = NULL;
NGG_PUBLIC EGLBoolean eglPresentationTimeANDROID(EGLDisplay dpy, EGLSurface surface, EGLnsecsANDROID time) {
    ensure_real();
    if (!g_eglPresentationTimeANDROID) g_eglPresentationTimeANDROID = (ngg_fn_eglPresentationTimeANDROID)ngg_real_sym("eglPresentationTimeANDROID");
    if (!g_eglPresentationTimeANDROID) return (EGLBoolean)0;
    return g_eglPresentationTimeANDROID(dpy, surface, time);
}

typedef EGLBoolean (*ngg_fn_eglQuerySurfacePointerANGLE)(EGLDisplay dpy, EGLSurface surface, EGLint attribute, void **value);
static ngg_fn_eglQuerySurfacePointerANGLE g_eglQuerySurfacePointerANGLE = NULL;
NGG_PUBLIC EGLBoolean eglQuerySurfacePointerANGLE(EGLDisplay dpy, EGLSurface surface, EGLint attribute, void **value) {
    ensure_real();
    if (!g_eglQuerySurfacePointerANGLE) g_eglQuerySurfacePointerANGLE = (ngg_fn_eglQuerySurfacePointerANGLE)ngg_real_sym("eglQuerySurfacePointerANGLE");
    if (!g_eglQuerySurfacePointerANGLE) return (EGLBoolean)0;
    return g_eglQuerySurfacePointerANGLE(dpy, surface, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglClientSignalSyncEXT)(EGLDisplay dpy, EGLSync sync, const EGLAttrib *attrib_list);
static ngg_fn_eglClientSignalSyncEXT g_eglClientSignalSyncEXT = NULL;
NGG_PUBLIC EGLBoolean eglClientSignalSyncEXT(EGLDisplay dpy, EGLSync sync, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglClientSignalSyncEXT) g_eglClientSignalSyncEXT = (ngg_fn_eglClientSignalSyncEXT)ngg_real_sym("eglClientSignalSyncEXT");
    if (!g_eglClientSignalSyncEXT) return (EGLBoolean)0;
    return g_eglClientSignalSyncEXT(dpy, sync, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglCompositorSetContextListEXT)(const EGLint *external_ref_ids, EGLint num_entries);
static ngg_fn_eglCompositorSetContextListEXT g_eglCompositorSetContextListEXT = NULL;
NGG_PUBLIC EGLBoolean eglCompositorSetContextListEXT(const EGLint *external_ref_ids, EGLint num_entries) {
    ensure_real();
    if (!g_eglCompositorSetContextListEXT) g_eglCompositorSetContextListEXT = (ngg_fn_eglCompositorSetContextListEXT)ngg_real_sym("eglCompositorSetContextListEXT");
    if (!g_eglCompositorSetContextListEXT) return (EGLBoolean)0;
    return g_eglCompositorSetContextListEXT(external_ref_ids, num_entries);
}

typedef EGLBoolean (*ngg_fn_eglCompositorSetContextAttributesEXT)(EGLint external_ref_id, const EGLint *context_attributes, EGLint num_entries);
static ngg_fn_eglCompositorSetContextAttributesEXT g_eglCompositorSetContextAttributesEXT = NULL;
NGG_PUBLIC EGLBoolean eglCompositorSetContextAttributesEXT(EGLint external_ref_id, const EGLint *context_attributes, EGLint num_entries) {
    ensure_real();
    if (!g_eglCompositorSetContextAttributesEXT) g_eglCompositorSetContextAttributesEXT = (ngg_fn_eglCompositorSetContextAttributesEXT)ngg_real_sym("eglCompositorSetContextAttributesEXT");
    if (!g_eglCompositorSetContextAttributesEXT) return (EGLBoolean)0;
    return g_eglCompositorSetContextAttributesEXT(external_ref_id, context_attributes, num_entries);
}

typedef EGLBoolean (*ngg_fn_eglCompositorSetWindowListEXT)(EGLint external_ref_id, const EGLint *external_win_ids, EGLint num_entries);
static ngg_fn_eglCompositorSetWindowListEXT g_eglCompositorSetWindowListEXT = NULL;
NGG_PUBLIC EGLBoolean eglCompositorSetWindowListEXT(EGLint external_ref_id, const EGLint *external_win_ids, EGLint num_entries) {
    ensure_real();
    if (!g_eglCompositorSetWindowListEXT) g_eglCompositorSetWindowListEXT = (ngg_fn_eglCompositorSetWindowListEXT)ngg_real_sym("eglCompositorSetWindowListEXT");
    if (!g_eglCompositorSetWindowListEXT) return (EGLBoolean)0;
    return g_eglCompositorSetWindowListEXT(external_ref_id, external_win_ids, num_entries);
}

typedef EGLBoolean (*ngg_fn_eglCompositorSetWindowAttributesEXT)(EGLint external_win_id, const EGLint *window_attributes, EGLint num_entries);
static ngg_fn_eglCompositorSetWindowAttributesEXT g_eglCompositorSetWindowAttributesEXT = NULL;
NGG_PUBLIC EGLBoolean eglCompositorSetWindowAttributesEXT(EGLint external_win_id, const EGLint *window_attributes, EGLint num_entries) {
    ensure_real();
    if (!g_eglCompositorSetWindowAttributesEXT) g_eglCompositorSetWindowAttributesEXT = (ngg_fn_eglCompositorSetWindowAttributesEXT)ngg_real_sym("eglCompositorSetWindowAttributesEXT");
    if (!g_eglCompositorSetWindowAttributesEXT) return (EGLBoolean)0;
    return g_eglCompositorSetWindowAttributesEXT(external_win_id, window_attributes, num_entries);
}

typedef EGLBoolean (*ngg_fn_eglCompositorBindTexWindowEXT)(EGLint external_win_id);
static ngg_fn_eglCompositorBindTexWindowEXT g_eglCompositorBindTexWindowEXT = NULL;
NGG_PUBLIC EGLBoolean eglCompositorBindTexWindowEXT(EGLint external_win_id) {
    ensure_real();
    if (!g_eglCompositorBindTexWindowEXT) g_eglCompositorBindTexWindowEXT = (ngg_fn_eglCompositorBindTexWindowEXT)ngg_real_sym("eglCompositorBindTexWindowEXT");
    if (!g_eglCompositorBindTexWindowEXT) return (EGLBoolean)0;
    return g_eglCompositorBindTexWindowEXT(external_win_id);
}

typedef EGLBoolean (*ngg_fn_eglCompositorSetSizeEXT)(EGLint external_win_id, EGLint width, EGLint height);
static ngg_fn_eglCompositorSetSizeEXT g_eglCompositorSetSizeEXT = NULL;
NGG_PUBLIC EGLBoolean eglCompositorSetSizeEXT(EGLint external_win_id, EGLint width, EGLint height) {
    ensure_real();
    if (!g_eglCompositorSetSizeEXT) g_eglCompositorSetSizeEXT = (ngg_fn_eglCompositorSetSizeEXT)ngg_real_sym("eglCompositorSetSizeEXT");
    if (!g_eglCompositorSetSizeEXT) return (EGLBoolean)0;
    return g_eglCompositorSetSizeEXT(external_win_id, width, height);
}

typedef EGLBoolean (*ngg_fn_eglCompositorSwapPolicyEXT)(EGLint external_win_id, EGLint policy);
static ngg_fn_eglCompositorSwapPolicyEXT g_eglCompositorSwapPolicyEXT = NULL;
NGG_PUBLIC EGLBoolean eglCompositorSwapPolicyEXT(EGLint external_win_id, EGLint policy) {
    ensure_real();
    if (!g_eglCompositorSwapPolicyEXT) g_eglCompositorSwapPolicyEXT = (ngg_fn_eglCompositorSwapPolicyEXT)ngg_real_sym("eglCompositorSwapPolicyEXT");
    if (!g_eglCompositorSwapPolicyEXT) return (EGLBoolean)0;
    return g_eglCompositorSwapPolicyEXT(external_win_id, policy);
}

typedef EGLBoolean (*ngg_fn_eglQueryDeviceAttribEXT)(EGLDeviceEXT device, EGLint attribute, EGLAttrib *value);
static ngg_fn_eglQueryDeviceAttribEXT g_eglQueryDeviceAttribEXT = NULL;
NGG_PUBLIC EGLBoolean eglQueryDeviceAttribEXT(EGLDeviceEXT device, EGLint attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryDeviceAttribEXT) g_eglQueryDeviceAttribEXT = (ngg_fn_eglQueryDeviceAttribEXT)ngg_real_sym("eglQueryDeviceAttribEXT");
    if (!g_eglQueryDeviceAttribEXT) return (EGLBoolean)0;
    return g_eglQueryDeviceAttribEXT(device, attribute, value);
}

typedef const char * (*ngg_fn_eglQueryDeviceStringEXT)(EGLDeviceEXT device, EGLint name);
static ngg_fn_eglQueryDeviceStringEXT g_eglQueryDeviceStringEXT = NULL;
NGG_PUBLIC const char * eglQueryDeviceStringEXT(EGLDeviceEXT device, EGLint name) {
    ensure_real();
    if (!g_eglQueryDeviceStringEXT) g_eglQueryDeviceStringEXT = (ngg_fn_eglQueryDeviceStringEXT)ngg_real_sym("eglQueryDeviceStringEXT");
    if (!g_eglQueryDeviceStringEXT) return (const char *)0;
    return g_eglQueryDeviceStringEXT(device, name);
}

typedef EGLBoolean (*ngg_fn_eglQueryDevicesEXT)(EGLint max_devices, EGLDeviceEXT *devices, EGLint *num_devices);
static ngg_fn_eglQueryDevicesEXT g_eglQueryDevicesEXT = NULL;
NGG_PUBLIC EGLBoolean eglQueryDevicesEXT(EGLint max_devices, EGLDeviceEXT *devices, EGLint *num_devices) {
    ensure_real();
    if (!g_eglQueryDevicesEXT) g_eglQueryDevicesEXT = (ngg_fn_eglQueryDevicesEXT)ngg_real_sym("eglQueryDevicesEXT");
    if (!g_eglQueryDevicesEXT) return (EGLBoolean)0;
    return g_eglQueryDevicesEXT(max_devices, devices, num_devices);
}

typedef EGLBoolean (*ngg_fn_eglQueryDisplayAttribEXT)(EGLDisplay dpy, EGLint attribute, EGLAttrib *value);
static ngg_fn_eglQueryDisplayAttribEXT g_eglQueryDisplayAttribEXT = NULL;
NGG_PUBLIC EGLBoolean eglQueryDisplayAttribEXT(EGLDisplay dpy, EGLint attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryDisplayAttribEXT) g_eglQueryDisplayAttribEXT = (ngg_fn_eglQueryDisplayAttribEXT)ngg_real_sym("eglQueryDisplayAttribEXT");
    if (!g_eglQueryDisplayAttribEXT) return (EGLBoolean)0;
    return g_eglQueryDisplayAttribEXT(dpy, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglQueryDmaBufFormatsEXT)(EGLDisplay dpy, EGLint max_formats, EGLint *formats, EGLint *num_formats);
static ngg_fn_eglQueryDmaBufFormatsEXT g_eglQueryDmaBufFormatsEXT = NULL;
NGG_PUBLIC EGLBoolean eglQueryDmaBufFormatsEXT(EGLDisplay dpy, EGLint max_formats, EGLint *formats, EGLint *num_formats) {
    ensure_real();
    if (!g_eglQueryDmaBufFormatsEXT) g_eglQueryDmaBufFormatsEXT = (ngg_fn_eglQueryDmaBufFormatsEXT)ngg_real_sym("eglQueryDmaBufFormatsEXT");
    if (!g_eglQueryDmaBufFormatsEXT) return (EGLBoolean)0;
    return g_eglQueryDmaBufFormatsEXT(dpy, max_formats, formats, num_formats);
}

typedef EGLBoolean (*ngg_fn_eglQueryDmaBufModifiersEXT)(EGLDisplay dpy, EGLint format, EGLint max_modifiers, EGLuint64KHR *modifiers, EGLBoolean *external_only, EGLint *num_modifiers);
static ngg_fn_eglQueryDmaBufModifiersEXT g_eglQueryDmaBufModifiersEXT = NULL;
NGG_PUBLIC EGLBoolean eglQueryDmaBufModifiersEXT(EGLDisplay dpy, EGLint format, EGLint max_modifiers, EGLuint64KHR *modifiers, EGLBoolean *external_only, EGLint *num_modifiers) {
    ensure_real();
    if (!g_eglQueryDmaBufModifiersEXT) g_eglQueryDmaBufModifiersEXT = (ngg_fn_eglQueryDmaBufModifiersEXT)ngg_real_sym("eglQueryDmaBufModifiersEXT");
    if (!g_eglQueryDmaBufModifiersEXT) return (EGLBoolean)0;
    return g_eglQueryDmaBufModifiersEXT(dpy, format, max_modifiers, modifiers, external_only, num_modifiers);
}

typedef EGLBoolean (*ngg_fn_eglGetOutputLayersEXT)(EGLDisplay dpy, const EGLAttrib *attrib_list, EGLOutputLayerEXT *layers, EGLint max_layers, EGLint *num_layers);
static ngg_fn_eglGetOutputLayersEXT g_eglGetOutputLayersEXT = NULL;
NGG_PUBLIC EGLBoolean eglGetOutputLayersEXT(EGLDisplay dpy, const EGLAttrib *attrib_list, EGLOutputLayerEXT *layers, EGLint max_layers, EGLint *num_layers) {
    ensure_real();
    if (!g_eglGetOutputLayersEXT) g_eglGetOutputLayersEXT = (ngg_fn_eglGetOutputLayersEXT)ngg_real_sym("eglGetOutputLayersEXT");
    if (!g_eglGetOutputLayersEXT) return (EGLBoolean)0;
    return g_eglGetOutputLayersEXT(dpy, attrib_list, layers, max_layers, num_layers);
}

typedef EGLBoolean (*ngg_fn_eglGetOutputPortsEXT)(EGLDisplay dpy, const EGLAttrib *attrib_list, EGLOutputPortEXT *ports, EGLint max_ports, EGLint *num_ports);
static ngg_fn_eglGetOutputPortsEXT g_eglGetOutputPortsEXT = NULL;
NGG_PUBLIC EGLBoolean eglGetOutputPortsEXT(EGLDisplay dpy, const EGLAttrib *attrib_list, EGLOutputPortEXT *ports, EGLint max_ports, EGLint *num_ports) {
    ensure_real();
    if (!g_eglGetOutputPortsEXT) g_eglGetOutputPortsEXT = (ngg_fn_eglGetOutputPortsEXT)ngg_real_sym("eglGetOutputPortsEXT");
    if (!g_eglGetOutputPortsEXT) return (EGLBoolean)0;
    return g_eglGetOutputPortsEXT(dpy, attrib_list, ports, max_ports, num_ports);
}

typedef EGLBoolean (*ngg_fn_eglOutputLayerAttribEXT)(EGLDisplay dpy, EGLOutputLayerEXT layer, EGLint attribute, EGLAttrib value);
static ngg_fn_eglOutputLayerAttribEXT g_eglOutputLayerAttribEXT = NULL;
NGG_PUBLIC EGLBoolean eglOutputLayerAttribEXT(EGLDisplay dpy, EGLOutputLayerEXT layer, EGLint attribute, EGLAttrib value) {
    ensure_real();
    if (!g_eglOutputLayerAttribEXT) g_eglOutputLayerAttribEXT = (ngg_fn_eglOutputLayerAttribEXT)ngg_real_sym("eglOutputLayerAttribEXT");
    if (!g_eglOutputLayerAttribEXT) return (EGLBoolean)0;
    return g_eglOutputLayerAttribEXT(dpy, layer, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglQueryOutputLayerAttribEXT)(EGLDisplay dpy, EGLOutputLayerEXT layer, EGLint attribute, EGLAttrib *value);
static ngg_fn_eglQueryOutputLayerAttribEXT g_eglQueryOutputLayerAttribEXT = NULL;
NGG_PUBLIC EGLBoolean eglQueryOutputLayerAttribEXT(EGLDisplay dpy, EGLOutputLayerEXT layer, EGLint attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryOutputLayerAttribEXT) g_eglQueryOutputLayerAttribEXT = (ngg_fn_eglQueryOutputLayerAttribEXT)ngg_real_sym("eglQueryOutputLayerAttribEXT");
    if (!g_eglQueryOutputLayerAttribEXT) return (EGLBoolean)0;
    return g_eglQueryOutputLayerAttribEXT(dpy, layer, attribute, value);
}

typedef const char * (*ngg_fn_eglQueryOutputLayerStringEXT)(EGLDisplay dpy, EGLOutputLayerEXT layer, EGLint name);
static ngg_fn_eglQueryOutputLayerStringEXT g_eglQueryOutputLayerStringEXT = NULL;
NGG_PUBLIC const char * eglQueryOutputLayerStringEXT(EGLDisplay dpy, EGLOutputLayerEXT layer, EGLint name) {
    ensure_real();
    if (!g_eglQueryOutputLayerStringEXT) g_eglQueryOutputLayerStringEXT = (ngg_fn_eglQueryOutputLayerStringEXT)ngg_real_sym("eglQueryOutputLayerStringEXT");
    if (!g_eglQueryOutputLayerStringEXT) return (const char *)0;
    return g_eglQueryOutputLayerStringEXT(dpy, layer, name);
}

typedef EGLBoolean (*ngg_fn_eglOutputPortAttribEXT)(EGLDisplay dpy, EGLOutputPortEXT port, EGLint attribute, EGLAttrib value);
static ngg_fn_eglOutputPortAttribEXT g_eglOutputPortAttribEXT = NULL;
NGG_PUBLIC EGLBoolean eglOutputPortAttribEXT(EGLDisplay dpy, EGLOutputPortEXT port, EGLint attribute, EGLAttrib value) {
    ensure_real();
    if (!g_eglOutputPortAttribEXT) g_eglOutputPortAttribEXT = (ngg_fn_eglOutputPortAttribEXT)ngg_real_sym("eglOutputPortAttribEXT");
    if (!g_eglOutputPortAttribEXT) return (EGLBoolean)0;
    return g_eglOutputPortAttribEXT(dpy, port, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglQueryOutputPortAttribEXT)(EGLDisplay dpy, EGLOutputPortEXT port, EGLint attribute, EGLAttrib *value);
static ngg_fn_eglQueryOutputPortAttribEXT g_eglQueryOutputPortAttribEXT = NULL;
NGG_PUBLIC EGLBoolean eglQueryOutputPortAttribEXT(EGLDisplay dpy, EGLOutputPortEXT port, EGLint attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryOutputPortAttribEXT) g_eglQueryOutputPortAttribEXT = (ngg_fn_eglQueryOutputPortAttribEXT)ngg_real_sym("eglQueryOutputPortAttribEXT");
    if (!g_eglQueryOutputPortAttribEXT) return (EGLBoolean)0;
    return g_eglQueryOutputPortAttribEXT(dpy, port, attribute, value);
}

typedef const char * (*ngg_fn_eglQueryOutputPortStringEXT)(EGLDisplay dpy, EGLOutputPortEXT port, EGLint name);
static ngg_fn_eglQueryOutputPortStringEXT g_eglQueryOutputPortStringEXT = NULL;
NGG_PUBLIC const char * eglQueryOutputPortStringEXT(EGLDisplay dpy, EGLOutputPortEXT port, EGLint name) {
    ensure_real();
    if (!g_eglQueryOutputPortStringEXT) g_eglQueryOutputPortStringEXT = (ngg_fn_eglQueryOutputPortStringEXT)ngg_real_sym("eglQueryOutputPortStringEXT");
    if (!g_eglQueryOutputPortStringEXT) return (const char *)0;
    return g_eglQueryOutputPortStringEXT(dpy, port, name);
}

typedef EGLDisplay (*ngg_fn_eglGetPlatformDisplayEXT)(EGLenum platform, void *native_display, const EGLint *attrib_list);
static ngg_fn_eglGetPlatformDisplayEXT g_eglGetPlatformDisplayEXT = NULL;
NGG_PUBLIC EGLDisplay eglGetPlatformDisplayEXT(EGLenum platform, void *native_display, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglGetPlatformDisplayEXT) g_eglGetPlatformDisplayEXT = (ngg_fn_eglGetPlatformDisplayEXT)ngg_real_sym("eglGetPlatformDisplayEXT");
    if (!g_eglGetPlatformDisplayEXT) return (EGLDisplay)0;
    return g_eglGetPlatformDisplayEXT(platform, native_display, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreatePlatformWindowSurfaceEXT)(EGLDisplay dpy, EGLConfig config, void *native_window, const EGLint *attrib_list);
static ngg_fn_eglCreatePlatformWindowSurfaceEXT g_eglCreatePlatformWindowSurfaceEXT = NULL;
NGG_PUBLIC EGLSurface eglCreatePlatformWindowSurfaceEXT(EGLDisplay dpy, EGLConfig config, void *native_window, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreatePlatformWindowSurfaceEXT) g_eglCreatePlatformWindowSurfaceEXT = (ngg_fn_eglCreatePlatformWindowSurfaceEXT)ngg_real_sym("eglCreatePlatformWindowSurfaceEXT");
    if (!g_eglCreatePlatformWindowSurfaceEXT) return (EGLSurface)0;
    return g_eglCreatePlatformWindowSurfaceEXT(dpy, config, native_window, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreatePlatformPixmapSurfaceEXT)(EGLDisplay dpy, EGLConfig config, void *native_pixmap, const EGLint *attrib_list);
static ngg_fn_eglCreatePlatformPixmapSurfaceEXT g_eglCreatePlatformPixmapSurfaceEXT = NULL;
NGG_PUBLIC EGLSurface eglCreatePlatformPixmapSurfaceEXT(EGLDisplay dpy, EGLConfig config, void *native_pixmap, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreatePlatformPixmapSurfaceEXT) g_eglCreatePlatformPixmapSurfaceEXT = (ngg_fn_eglCreatePlatformPixmapSurfaceEXT)ngg_real_sym("eglCreatePlatformPixmapSurfaceEXT");
    if (!g_eglCreatePlatformPixmapSurfaceEXT) return (EGLSurface)0;
    return g_eglCreatePlatformPixmapSurfaceEXT(dpy, config, native_pixmap, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglStreamConsumerOutputEXT)(EGLDisplay dpy, EGLStreamKHR stream, EGLOutputLayerEXT layer);
static ngg_fn_eglStreamConsumerOutputEXT g_eglStreamConsumerOutputEXT = NULL;
NGG_PUBLIC EGLBoolean eglStreamConsumerOutputEXT(EGLDisplay dpy, EGLStreamKHR stream, EGLOutputLayerEXT layer) {
    ensure_real();
    if (!g_eglStreamConsumerOutputEXT) g_eglStreamConsumerOutputEXT = (ngg_fn_eglStreamConsumerOutputEXT)ngg_real_sym("eglStreamConsumerOutputEXT");
    if (!g_eglStreamConsumerOutputEXT) return (EGLBoolean)0;
    return g_eglStreamConsumerOutputEXT(dpy, stream, layer);
}

typedef EGLBoolean (*ngg_fn_eglUnsignalSyncEXT)(EGLDisplay dpy, EGLSync sync, const EGLAttrib *attrib_list);
static ngg_fn_eglUnsignalSyncEXT g_eglUnsignalSyncEXT = NULL;
NGG_PUBLIC EGLBoolean eglUnsignalSyncEXT(EGLDisplay dpy, EGLSync sync, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglUnsignalSyncEXT) g_eglUnsignalSyncEXT = (ngg_fn_eglUnsignalSyncEXT)ngg_real_sym("eglUnsignalSyncEXT");
    if (!g_eglUnsignalSyncEXT) return (EGLBoolean)0;
    return g_eglUnsignalSyncEXT(dpy, sync, attrib_list);
}

typedef EGLSurface (*ngg_fn_eglCreatePixmapSurfaceHI)(EGLDisplay dpy, EGLConfig config, struct EGLClientPixmapHI *pixmap);
static ngg_fn_eglCreatePixmapSurfaceHI g_eglCreatePixmapSurfaceHI = NULL;
NGG_PUBLIC EGLSurface eglCreatePixmapSurfaceHI(EGLDisplay dpy, EGLConfig config, struct EGLClientPixmapHI *pixmap) {
    ensure_real();
    if (!g_eglCreatePixmapSurfaceHI) g_eglCreatePixmapSurfaceHI = (ngg_fn_eglCreatePixmapSurfaceHI)ngg_real_sym("eglCreatePixmapSurfaceHI");
    if (!g_eglCreatePixmapSurfaceHI) return (EGLSurface)0;
    return g_eglCreatePixmapSurfaceHI(dpy, config, pixmap);
}

typedef EGLImageKHR (*ngg_fn_eglCreateDRMImageMESA)(EGLDisplay dpy, const EGLint *attrib_list);
static ngg_fn_eglCreateDRMImageMESA g_eglCreateDRMImageMESA = NULL;
NGG_PUBLIC EGLImageKHR eglCreateDRMImageMESA(EGLDisplay dpy, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateDRMImageMESA) g_eglCreateDRMImageMESA = (ngg_fn_eglCreateDRMImageMESA)ngg_real_sym("eglCreateDRMImageMESA");
    if (!g_eglCreateDRMImageMESA) return (EGLImageKHR)0;
    return g_eglCreateDRMImageMESA(dpy, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglExportDRMImageMESA)(EGLDisplay dpy, EGLImageKHR image, EGLint *name, EGLint *handle, EGLint *stride);
static ngg_fn_eglExportDRMImageMESA g_eglExportDRMImageMESA = NULL;
NGG_PUBLIC EGLBoolean eglExportDRMImageMESA(EGLDisplay dpy, EGLImageKHR image, EGLint *name, EGLint *handle, EGLint *stride) {
    ensure_real();
    if (!g_eglExportDRMImageMESA) g_eglExportDRMImageMESA = (ngg_fn_eglExportDRMImageMESA)ngg_real_sym("eglExportDRMImageMESA");
    if (!g_eglExportDRMImageMESA) return (EGLBoolean)0;
    return g_eglExportDRMImageMESA(dpy, image, name, handle, stride);
}

typedef EGLBoolean (*ngg_fn_eglExportDMABUFImageQueryMESA)(EGLDisplay dpy, EGLImageKHR image, int *fourcc, int *num_planes, EGLuint64KHR *modifiers);
static ngg_fn_eglExportDMABUFImageQueryMESA g_eglExportDMABUFImageQueryMESA = NULL;
NGG_PUBLIC EGLBoolean eglExportDMABUFImageQueryMESA(EGLDisplay dpy, EGLImageKHR image, int *fourcc, int *num_planes, EGLuint64KHR *modifiers) {
    ensure_real();
    if (!g_eglExportDMABUFImageQueryMESA) g_eglExportDMABUFImageQueryMESA = (ngg_fn_eglExportDMABUFImageQueryMESA)ngg_real_sym("eglExportDMABUFImageQueryMESA");
    if (!g_eglExportDMABUFImageQueryMESA) return (EGLBoolean)0;
    return g_eglExportDMABUFImageQueryMESA(dpy, image, fourcc, num_planes, modifiers);
}

typedef EGLBoolean (*ngg_fn_eglExportDMABUFImageMESA)(EGLDisplay dpy, EGLImageKHR image, int *fds, EGLint *strides, EGLint *offsets);
static ngg_fn_eglExportDMABUFImageMESA g_eglExportDMABUFImageMESA = NULL;
NGG_PUBLIC EGLBoolean eglExportDMABUFImageMESA(EGLDisplay dpy, EGLImageKHR image, int *fds, EGLint *strides, EGLint *offsets) {
    ensure_real();
    if (!g_eglExportDMABUFImageMESA) g_eglExportDMABUFImageMESA = (ngg_fn_eglExportDMABUFImageMESA)ngg_real_sym("eglExportDMABUFImageMESA");
    if (!g_eglExportDMABUFImageMESA) return (EGLBoolean)0;
    return g_eglExportDMABUFImageMESA(dpy, image, fds, strides, offsets);
}

typedef EGLBoolean (*ngg_fn_eglSwapBuffersRegionNOK)(EGLDisplay dpy, EGLSurface surface, EGLint numRects, const EGLint *rects);
static ngg_fn_eglSwapBuffersRegionNOK g_eglSwapBuffersRegionNOK = NULL;
NGG_PUBLIC EGLBoolean eglSwapBuffersRegionNOK(EGLDisplay dpy, EGLSurface surface, EGLint numRects, const EGLint *rects) {
    ensure_real();
    if (!g_eglSwapBuffersRegionNOK) g_eglSwapBuffersRegionNOK = (ngg_fn_eglSwapBuffersRegionNOK)ngg_real_sym("eglSwapBuffersRegionNOK");
    if (!g_eglSwapBuffersRegionNOK) return (EGLBoolean)0;
    return g_eglSwapBuffersRegionNOK(dpy, surface, numRects, rects);
}

typedef EGLBoolean (*ngg_fn_eglSwapBuffersRegion2NOK)(EGLDisplay dpy, EGLSurface surface, EGLint numRects, const EGLint *rects);
static ngg_fn_eglSwapBuffersRegion2NOK g_eglSwapBuffersRegion2NOK = NULL;
NGG_PUBLIC EGLBoolean eglSwapBuffersRegion2NOK(EGLDisplay dpy, EGLSurface surface, EGLint numRects, const EGLint *rects) {
    ensure_real();
    if (!g_eglSwapBuffersRegion2NOK) g_eglSwapBuffersRegion2NOK = (ngg_fn_eglSwapBuffersRegion2NOK)ngg_real_sym("eglSwapBuffersRegion2NOK");
    if (!g_eglSwapBuffersRegion2NOK) return (EGLBoolean)0;
    return g_eglSwapBuffersRegion2NOK(dpy, surface, numRects, rects);
}

typedef EGLBoolean (*ngg_fn_eglQueryNativeDisplayNV)(EGLDisplay dpy, EGLNativeDisplayType *display_id);
static ngg_fn_eglQueryNativeDisplayNV g_eglQueryNativeDisplayNV = NULL;
NGG_PUBLIC EGLBoolean eglQueryNativeDisplayNV(EGLDisplay dpy, EGLNativeDisplayType *display_id) {
    ensure_real();
    if (!g_eglQueryNativeDisplayNV) g_eglQueryNativeDisplayNV = (ngg_fn_eglQueryNativeDisplayNV)ngg_real_sym("eglQueryNativeDisplayNV");
    if (!g_eglQueryNativeDisplayNV) return (EGLBoolean)0;
    return g_eglQueryNativeDisplayNV(dpy, display_id);
}

typedef EGLBoolean (*ngg_fn_eglQueryNativeWindowNV)(EGLDisplay dpy, EGLSurface surf, EGLNativeWindowType *window);
static ngg_fn_eglQueryNativeWindowNV g_eglQueryNativeWindowNV = NULL;
NGG_PUBLIC EGLBoolean eglQueryNativeWindowNV(EGLDisplay dpy, EGLSurface surf, EGLNativeWindowType *window) {
    ensure_real();
    if (!g_eglQueryNativeWindowNV) g_eglQueryNativeWindowNV = (ngg_fn_eglQueryNativeWindowNV)ngg_real_sym("eglQueryNativeWindowNV");
    if (!g_eglQueryNativeWindowNV) return (EGLBoolean)0;
    return g_eglQueryNativeWindowNV(dpy, surf, window);
}

typedef EGLBoolean (*ngg_fn_eglQueryNativePixmapNV)(EGLDisplay dpy, EGLSurface surf, EGLNativePixmapType *pixmap);
static ngg_fn_eglQueryNativePixmapNV g_eglQueryNativePixmapNV = NULL;
NGG_PUBLIC EGLBoolean eglQueryNativePixmapNV(EGLDisplay dpy, EGLSurface surf, EGLNativePixmapType *pixmap) {
    ensure_real();
    if (!g_eglQueryNativePixmapNV) g_eglQueryNativePixmapNV = (ngg_fn_eglQueryNativePixmapNV)ngg_real_sym("eglQueryNativePixmapNV");
    if (!g_eglQueryNativePixmapNV) return (EGLBoolean)0;
    return g_eglQueryNativePixmapNV(dpy, surf, pixmap);
}

typedef EGLBoolean (*ngg_fn_eglPostSubBufferNV)(EGLDisplay dpy, EGLSurface surface, EGLint x, EGLint y, EGLint width, EGLint height);
static ngg_fn_eglPostSubBufferNV g_eglPostSubBufferNV = NULL;
NGG_PUBLIC EGLBoolean eglPostSubBufferNV(EGLDisplay dpy, EGLSurface surface, EGLint x, EGLint y, EGLint width, EGLint height) {
    ensure_real();
    if (!g_eglPostSubBufferNV) g_eglPostSubBufferNV = (ngg_fn_eglPostSubBufferNV)ngg_real_sym("eglPostSubBufferNV");
    if (!g_eglPostSubBufferNV) return (EGLBoolean)0;
    return g_eglPostSubBufferNV(dpy, surface, x, y, width, height);
}

typedef EGLBoolean (*ngg_fn_eglStreamConsumerGLTextureExternalAttribsNV)(EGLDisplay dpy, EGLStreamKHR stream, const EGLAttrib *attrib_list);
static ngg_fn_eglStreamConsumerGLTextureExternalAttribsNV g_eglStreamConsumerGLTextureExternalAttribsNV = NULL;
NGG_PUBLIC EGLBoolean eglStreamConsumerGLTextureExternalAttribsNV(EGLDisplay dpy, EGLStreamKHR stream, const EGLAttrib *attrib_list) {
    ensure_real();
    if (!g_eglStreamConsumerGLTextureExternalAttribsNV) g_eglStreamConsumerGLTextureExternalAttribsNV = (ngg_fn_eglStreamConsumerGLTextureExternalAttribsNV)ngg_real_sym("eglStreamConsumerGLTextureExternalAttribsNV");
    if (!g_eglStreamConsumerGLTextureExternalAttribsNV) return (EGLBoolean)0;
    return g_eglStreamConsumerGLTextureExternalAttribsNV(dpy, stream, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglStreamFlushNV)(EGLDisplay dpy, EGLStreamKHR stream);
static ngg_fn_eglStreamFlushNV g_eglStreamFlushNV = NULL;
NGG_PUBLIC EGLBoolean eglStreamFlushNV(EGLDisplay dpy, EGLStreamKHR stream) {
    ensure_real();
    if (!g_eglStreamFlushNV) g_eglStreamFlushNV = (ngg_fn_eglStreamFlushNV)ngg_real_sym("eglStreamFlushNV");
    if (!g_eglStreamFlushNV) return (EGLBoolean)0;
    return g_eglStreamFlushNV(dpy, stream);
}

typedef EGLBoolean (*ngg_fn_eglQueryDisplayAttribNV)(EGLDisplay dpy, EGLint attribute, EGLAttrib *value);
static ngg_fn_eglQueryDisplayAttribNV g_eglQueryDisplayAttribNV = NULL;
NGG_PUBLIC EGLBoolean eglQueryDisplayAttribNV(EGLDisplay dpy, EGLint attribute, EGLAttrib *value) {
    ensure_real();
    if (!g_eglQueryDisplayAttribNV) g_eglQueryDisplayAttribNV = (ngg_fn_eglQueryDisplayAttribNV)ngg_real_sym("eglQueryDisplayAttribNV");
    if (!g_eglQueryDisplayAttribNV) return (EGLBoolean)0;
    return g_eglQueryDisplayAttribNV(dpy, attribute, value);
}

typedef EGLBoolean (*ngg_fn_eglSetStreamMetadataNV)(EGLDisplay dpy, EGLStreamKHR stream, EGLint n, EGLint offset, EGLint size, const void *data);
static ngg_fn_eglSetStreamMetadataNV g_eglSetStreamMetadataNV = NULL;
NGG_PUBLIC EGLBoolean eglSetStreamMetadataNV(EGLDisplay dpy, EGLStreamKHR stream, EGLint n, EGLint offset, EGLint size, const void *data) {
    ensure_real();
    if (!g_eglSetStreamMetadataNV) g_eglSetStreamMetadataNV = (ngg_fn_eglSetStreamMetadataNV)ngg_real_sym("eglSetStreamMetadataNV");
    if (!g_eglSetStreamMetadataNV) return (EGLBoolean)0;
    return g_eglSetStreamMetadataNV(dpy, stream, n, offset, size, data);
}

typedef EGLBoolean (*ngg_fn_eglQueryStreamMetadataNV)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum name, EGLint n, EGLint offset, EGLint size, void *data);
static ngg_fn_eglQueryStreamMetadataNV g_eglQueryStreamMetadataNV = NULL;
NGG_PUBLIC EGLBoolean eglQueryStreamMetadataNV(EGLDisplay dpy, EGLStreamKHR stream, EGLenum name, EGLint n, EGLint offset, EGLint size, void *data) {
    ensure_real();
    if (!g_eglQueryStreamMetadataNV) g_eglQueryStreamMetadataNV = (ngg_fn_eglQueryStreamMetadataNV)ngg_real_sym("eglQueryStreamMetadataNV");
    if (!g_eglQueryStreamMetadataNV) return (EGLBoolean)0;
    return g_eglQueryStreamMetadataNV(dpy, stream, name, n, offset, size, data);
}

typedef EGLBoolean (*ngg_fn_eglResetStreamNV)(EGLDisplay dpy, EGLStreamKHR stream);
static ngg_fn_eglResetStreamNV g_eglResetStreamNV = NULL;
NGG_PUBLIC EGLBoolean eglResetStreamNV(EGLDisplay dpy, EGLStreamKHR stream) {
    ensure_real();
    if (!g_eglResetStreamNV) g_eglResetStreamNV = (ngg_fn_eglResetStreamNV)ngg_real_sym("eglResetStreamNV");
    if (!g_eglResetStreamNV) return (EGLBoolean)0;
    return g_eglResetStreamNV(dpy, stream);
}

typedef EGLSyncKHR (*ngg_fn_eglCreateStreamSyncNV)(EGLDisplay dpy, EGLStreamKHR stream, EGLenum type, const EGLint *attrib_list);
static ngg_fn_eglCreateStreamSyncNV g_eglCreateStreamSyncNV = NULL;
NGG_PUBLIC EGLSyncKHR eglCreateStreamSyncNV(EGLDisplay dpy, EGLStreamKHR stream, EGLenum type, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateStreamSyncNV) g_eglCreateStreamSyncNV = (ngg_fn_eglCreateStreamSyncNV)ngg_real_sym("eglCreateStreamSyncNV");
    if (!g_eglCreateStreamSyncNV) return (EGLSyncKHR)0;
    return g_eglCreateStreamSyncNV(dpy, stream, type, attrib_list);
}

typedef EGLSyncNV (*ngg_fn_eglCreateFenceSyncNV)(EGLDisplay dpy, EGLenum condition, const EGLint *attrib_list);
static ngg_fn_eglCreateFenceSyncNV g_eglCreateFenceSyncNV = NULL;
NGG_PUBLIC EGLSyncNV eglCreateFenceSyncNV(EGLDisplay dpy, EGLenum condition, const EGLint *attrib_list) {
    ensure_real();
    if (!g_eglCreateFenceSyncNV) g_eglCreateFenceSyncNV = (ngg_fn_eglCreateFenceSyncNV)ngg_real_sym("eglCreateFenceSyncNV");
    if (!g_eglCreateFenceSyncNV) return (EGLSyncNV)0;
    return g_eglCreateFenceSyncNV(dpy, condition, attrib_list);
}

typedef EGLBoolean (*ngg_fn_eglDestroySyncNV)(EGLSyncNV sync);
static ngg_fn_eglDestroySyncNV g_eglDestroySyncNV = NULL;
NGG_PUBLIC EGLBoolean eglDestroySyncNV(EGLSyncNV sync) {
    ensure_real();
    if (!g_eglDestroySyncNV) g_eglDestroySyncNV = (ngg_fn_eglDestroySyncNV)ngg_real_sym("eglDestroySyncNV");
    if (!g_eglDestroySyncNV) return (EGLBoolean)0;
    return g_eglDestroySyncNV(sync);
}

typedef EGLBoolean (*ngg_fn_eglFenceNV)(EGLSyncNV sync);
static ngg_fn_eglFenceNV g_eglFenceNV = NULL;
NGG_PUBLIC EGLBoolean eglFenceNV(EGLSyncNV sync) {
    ensure_real();
    if (!g_eglFenceNV) g_eglFenceNV = (ngg_fn_eglFenceNV)ngg_real_sym("eglFenceNV");
    if (!g_eglFenceNV) return (EGLBoolean)0;
    return g_eglFenceNV(sync);
}

typedef EGLint (*ngg_fn_eglClientWaitSyncNV)(EGLSyncNV sync, EGLint flags, EGLTimeNV timeout);
static ngg_fn_eglClientWaitSyncNV g_eglClientWaitSyncNV = NULL;
NGG_PUBLIC EGLint eglClientWaitSyncNV(EGLSyncNV sync, EGLint flags, EGLTimeNV timeout) {
    ensure_real();
    if (!g_eglClientWaitSyncNV) g_eglClientWaitSyncNV = (ngg_fn_eglClientWaitSyncNV)ngg_real_sym("eglClientWaitSyncNV");
    if (!g_eglClientWaitSyncNV) return (EGLint)0;
    return g_eglClientWaitSyncNV(sync, flags, timeout);
}

typedef EGLBoolean (*ngg_fn_eglSignalSyncNV)(EGLSyncNV sync, EGLenum mode);
static ngg_fn_eglSignalSyncNV g_eglSignalSyncNV = NULL;
NGG_PUBLIC EGLBoolean eglSignalSyncNV(EGLSyncNV sync, EGLenum mode) {
    ensure_real();
    if (!g_eglSignalSyncNV) g_eglSignalSyncNV = (ngg_fn_eglSignalSyncNV)ngg_real_sym("eglSignalSyncNV");
    if (!g_eglSignalSyncNV) return (EGLBoolean)0;
    return g_eglSignalSyncNV(sync, mode);
}

typedef EGLBoolean (*ngg_fn_eglGetSyncAttribNV)(EGLSyncNV sync, EGLint attribute, EGLint *value);
static ngg_fn_eglGetSyncAttribNV g_eglGetSyncAttribNV = NULL;
NGG_PUBLIC EGLBoolean eglGetSyncAttribNV(EGLSyncNV sync, EGLint attribute, EGLint *value) {
    ensure_real();
    if (!g_eglGetSyncAttribNV) g_eglGetSyncAttribNV = (ngg_fn_eglGetSyncAttribNV)ngg_real_sym("eglGetSyncAttribNV");
    if (!g_eglGetSyncAttribNV) return (EGLBoolean)0;
    return g_eglGetSyncAttribNV(sync, attribute, value);
}

typedef EGLuint64NV (*ngg_fn_eglGetSystemTimeFrequencyNV)(void);
static ngg_fn_eglGetSystemTimeFrequencyNV g_eglGetSystemTimeFrequencyNV = NULL;
NGG_PUBLIC EGLuint64NV eglGetSystemTimeFrequencyNV(void) {
    ensure_real();
    if (!g_eglGetSystemTimeFrequencyNV) g_eglGetSystemTimeFrequencyNV = (ngg_fn_eglGetSystemTimeFrequencyNV)ngg_real_sym("eglGetSystemTimeFrequencyNV");
    if (!g_eglGetSystemTimeFrequencyNV) return (EGLuint64NV)0;
    return g_eglGetSystemTimeFrequencyNV();
}

typedef EGLuint64NV (*ngg_fn_eglGetSystemTimeNV)(void);
static ngg_fn_eglGetSystemTimeNV g_eglGetSystemTimeNV = NULL;
NGG_PUBLIC EGLuint64NV eglGetSystemTimeNV(void) {
    ensure_real();
    if (!g_eglGetSystemTimeNV) g_eglGetSystemTimeNV = (ngg_fn_eglGetSystemTimeNV)ngg_real_sym("eglGetSystemTimeNV");
    if (!g_eglGetSystemTimeNV) return (EGLuint64NV)0;
    return g_eglGetSystemTimeNV();
}

// ---- Swap interception ----

static int query_surface_size(EGLDisplay dpy, EGLSurface surface, int* w, int* h) {
    static EGLBoolean (*real_query)(EGLDisplay, EGLSurface, EGLint, EGLint*) = NULL;
    if (!real_query) real_query = (EGLBoolean (*)(EGLDisplay, EGLSurface, EGLint, EGLint*))ngg_real_sym("eglQuerySurface");
    if (!real_query) return 0;
    EGLint ww = 0, hh = 0;
    if (!real_query(dpy, surface, EGL_WIDTH, &ww)) return 0;
    if (!real_query(dpy, surface, EGL_HEIGHT, &hh)) return 0;
    if (ww <= 0 || hh <= 0) return 0;
    *w = (int)ww;
    *h = (int)hh;
    return 1;
}

NGG_PUBLIC EGLBoolean eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    typedef EGLBoolean (*fn_t)(EGLDisplay, EGLSurface);
    ensure_real();
    resolve_late();
    static fn_t real_fn = NULL;
    if (!real_fn) real_fn = (fn_t)ngg_real_sym("eglSwapBuffers");
    if (!real_fn) return EGL_FALSE;
    int w = 0, h = 0;
    int ok = query_surface_size(dpy, surface, &w, &h);
    if (ok && g_swap_pre) ((void (*)(int, int))g_swap_pre)(w, h);
    EGLBoolean r = real_fn(dpy, surface);
    if (ok && g_swap_post) ((void (*)(void))g_swap_post)();
    return r;
}

NGG_PUBLIC EGLBoolean eglSwapBuffersWithDamageKHR(EGLDisplay dpy, EGLSurface surface, EGLint* rects, EGLint n_rects) {
    typedef EGLBoolean (*fn_t)(EGLDisplay, EGLSurface, EGLint*, EGLint);
    ensure_real();
    resolve_late();
    static fn_t real_fn = NULL;
    if (!real_fn) real_fn = (fn_t)ngg_real_sym("eglSwapBuffersWithDamageKHR");
    if (!real_fn) return eglSwapBuffers(dpy, surface);
    int w = 0, h = 0;
    int ok = query_surface_size(dpy, surface, &w, &h);
    if (ok && g_swap_pre) ((void (*)(int, int))g_swap_pre)(w, h);
    EGLBoolean r = real_fn(dpy, surface, rects, n_rects);
    if (ok && g_swap_post) ((void (*)(void))g_swap_post)();
    return r;
}

NGG_PUBLIC EGLBoolean eglSwapBuffersWithDamageEXT(EGLDisplay dpy, EGLSurface surface, EGLint* rects, EGLint n_rects) {
    typedef EGLBoolean (*fn_t)(EGLDisplay, EGLSurface, EGLint*, EGLint);
    ensure_real();
    resolve_late();
    static fn_t real_fn = NULL;
    if (!real_fn) real_fn = (fn_t)ngg_real_sym("eglSwapBuffersWithDamageEXT");
    if (!real_fn) return eglSwapBuffers(dpy, surface);
    int w = 0, h = 0;
    int ok = query_surface_size(dpy, surface, &w, &h);
    if (ok && g_swap_pre) ((void (*)(int, int))g_swap_pre)(w, h);
    EGLBoolean r = real_fn(dpy, surface, rects, n_rects);
    if (ok && g_swap_post) ((void (*)(void))g_swap_post)();
    return r;
}

// ---- eglGetProcAddress ----
static const ngg_wrap_entry_t g_wrap_entries[] = {
    {"eglSwapBuffers", (void*)eglSwapBuffers},
    {"eglSwapBuffersWithDamageKHR", (void*)eglSwapBuffersWithDamageKHR},
    {"eglSwapBuffersWithDamageEXT", (void*)eglSwapBuffersWithDamageEXT},
};

NGG_PUBLIC __eglMustCastToProperFunctionPointerType eglGetProcAddress(const char* procname) {
    if (!procname) return NULL;
    for (size_t i = 0; i < sizeof(g_wrap_entries) / sizeof(g_wrap_entries[0]); ++i) {
        if (strcmp(g_wrap_entries[i].name, procname) == 0) {
            return (__eglMustCastToProperFunctionPointerType)g_wrap_entries[i].fn;
        }
    }
    ensure_real();
    if (!g_real_egl) return NULL;
    static ngg_real_getproc_t real_gp = NULL;
    if (!real_gp) real_gp = (ngg_real_getproc_t)dlsym(g_real_egl, "eglGetProcAddress");
    if (real_gp) return real_gp(procname);
    return (__eglMustCastToProperFunctionPointerType)dlsym(g_real_egl, procname);
}
