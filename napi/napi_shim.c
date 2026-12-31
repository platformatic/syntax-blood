#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static void* get_sym(const char* name) {
    HMODULE h = GetModuleHandleA(NULL);
    void* p = h ? (void*)GetProcAddress((HMODULE)h, name) : 0;
    if (!p) {
        h = GetModuleHandleA("node.dll");
        p = h ? (void*)GetProcAddress((HMODULE)h, name) : 0;
    }
    return p;
}
#else
#include <dlfcn.h>
static void* get_sym(const char* name) {
    return dlsym(RTLD_DEFAULT, name);
}
#endif
typedef void* napi_env;
typedef void* napi_value;
typedef void* napi_callback_info;
typedef int32_t napi_status;
typedef napi_value (*napi_callback)(napi_env, napi_callback_info);
typedef void* (*resolve_fn)(const char*);
#define LOAD(name) static resolve_fn f = 0; if (!f) f = get_sym(name)
napi_status napi_create_int64(napi_env env, int64_t value, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, int64_t, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_int64");
    return fn(env, value, result);
}
napi_status napi_get_value_int64(napi_env env, napi_value value, int64_t* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, int64_t*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_value_int64");
    return fn(env, value, result);
}
napi_status napi_get_value_string_utf8(napi_env env, napi_value value, char* buf, size_t bufsize, size_t* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, char*, size_t, size_t*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_value_string_utf8");
    return fn(env, value, buf, bufsize, result);
}
napi_status napi_create_string_utf8(napi_env env, const char* str, size_t length, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, const char*, size_t, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_string_utf8");
    return fn(env, str, length, result);
}
napi_status blood_napi_create_string(napi_env env, const char* data, size_t len, napi_value* result) {
    char* tmp = (char*)malloc(len + 1);
    if (!tmp) return 1;
    if (len) memcpy(tmp, data, len);
    tmp[len] = 0;
    napi_status st = napi_create_string_utf8(env, tmp, len, result);
    free(tmp);
    return st;
}
napi_status blood_napi_get_string(napi_env env, napi_value value, char* buf, size_t cap, size_t* out_len) {
    return napi_get_value_string_utf8(env, value, buf, cap, out_len);
}
napi_status napi_create_function(napi_env env, const char* name, size_t length, napi_callback cb, void* data, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, const char*, size_t, napi_callback, void*, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_function");
    return fn(env, name, length, cb, data, result);
}
napi_status napi_set_named_property(napi_env env, napi_value object, const char* name, napi_value value) {
    typedef napi_status (*fn_t)(napi_env, napi_value, const char*, napi_value);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_set_named_property");
    return fn(env, object, name, value);
}
/*
 * A Blood entry point that traps (a failed assertion, an index out of range,
 * arithmetic overflow) unwinds to the C boundary and returns zero, which
 * JavaScript would see as a silent `undefined`. Every callback therefore runs
 * through this trampoline, which turns a trap into a thrown `ERR_BLOOD_TRAP`.
 * The Blood callback itself travels in the function's `data` slot.
 */
#ifndef __wasm__
extern int32_t blood_last_trap_code(void);
extern const char* blood_last_trap_msg(void);
#endif

static napi_value blood_call_checked(napi_env env, napi_callback_info info, napi_callback cb) {
    napi_value result = cb(env, info);
#ifndef __wasm__
    if (blood_last_trap_code() != 0) {
        typedef napi_status (*throw_fn_t)(napi_env, const char*, const char*);
        static throw_fn_t throw_error = 0; if (!throw_error) throw_error = (throw_fn_t)get_sym("napi_throw_error");
        const char* msg = blood_last_trap_msg();
        if (throw_error) throw_error(env, "ERR_BLOOD_TRAP", msg && msg[0] ? msg : "Blood native function trapped");
        return 0;
    }
#endif
    return result;
}

static napi_value blood_trampoline(napi_env env, napi_callback_info info) {
    typedef napi_status (*info_fn_t)(napi_env, napi_callback_info, size_t*, napi_value*, napi_value*, void**);
    static info_fn_t get_info = 0; if (!get_info) get_info = (info_fn_t)get_sym("napi_get_cb_info");
    size_t argc = 0;
    void* data = 0;
    if (!get_info || get_info(env, info, &argc, 0, 0, &data) != 0 || !data) return 0;
    return blood_call_checked(env, info, (napi_callback)data);
}

napi_status blood_napi_create_function(napi_env env, const char* name, size_t len, napi_callback cb, void* data, napi_value* result) {
    (void)data;
    char* tmp = (char*)malloc(len + 1);
    if (!tmp) return 1;
    if (len) memcpy(tmp, name, len);
    tmp[len] = 0;
    napi_status st = napi_create_function(env, tmp, len, blood_trampoline, (void*)cb, result);
    free(tmp);
    return st;
}
napi_status blood_napi_set_named_property(napi_env env, napi_value object, const char* name, size_t len, napi_value value) {
    char* tmp = (char*)malloc(len + 1);
    if (!tmp) return 1;
    if (len) memcpy(tmp, name, len);
    tmp[len] = 0;
    napi_status st = napi_set_named_property(env, object, tmp, value);
    free(tmp);
    return st;
}
napi_status blood_napi_get_cb_args(napi_env env, napi_callback_info info, napi_value* argv, size_t cap, size_t* out_argc) {
    typedef napi_status (*fn_t)(napi_env, napi_callback_info, size_t*, napi_value*, napi_value*, void**);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_cb_info");
    size_t argc = cap;
    napi_status st = fn(env, info, &argc, argv, 0, 0);
    if (out_argc) *out_argc = argc;
    return st;
}
napi_status blood_napi_get_string_len(napi_env env, napi_value value, size_t* out_len) {
    return napi_get_value_string_utf8(env, value, 0, 0, out_len);
}
napi_status blood_napi_get_arg_count(napi_env env, napi_callback_info info, uint32_t* out) {
    typedef napi_status (*fn_t)(napi_env, napi_callback_info, size_t*, napi_value*, napi_value*, void**);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_cb_info");
    size_t argc = 0;
    napi_status st = fn(env, info, &argc, 0, 0, 0);
    if (st == 0 && out) *out = (uint32_t)argc;
    return st;
}
napi_status blood_napi_get_arg(napi_env env, napi_callback_info info, uint32_t index, napi_value* out) {
    typedef napi_status (*fn_t)(napi_env, napi_callback_info, size_t*, napi_value*, napi_value*, void**);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_cb_info");
    size_t argc = 0;
    napi_status st = fn(env, info, &argc, 0, 0, 0);
    if (st != 0) return st;
    if (index >= argc) return 1;
    napi_value stack[16];
    napi_value* argv = stack;
    int heap = 0;
    if (argc > 16) { argv = (napi_value*)malloc(argc * sizeof(napi_value)); heap = argv != 0; if (!heap) return 1; }
    size_t n = argc;
    st = fn(env, info, &n, argv, 0, 0);
    if (st == 0 && out && index < n) *out = argv[index];
    if (heap) free(argv);
    return st;
}
napi_status blood_napi_throw_blood_error(napi_env env) {
    typedef napi_status (*fn_t)(napi_env, const char*, const char*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_throw_error");
    return fn ? fn(env, "ERR_BLOOD", "Blood native function failed") : 1;
}
/* Throws a JavaScript `Error` with the given `code` and `message`. */
napi_status blood_napi_throw_error(napi_env env, const char* code, size_t code_len, const char* msg, size_t msg_len) {
    typedef napi_status (*fn_t)(napi_env, const char*, const char*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_throw_error");
    if (!fn) return 1;
    char* buf = (char*)malloc(code_len + msg_len + 2);
    if (!buf) return 9;
    if (code_len) memcpy(buf, code, code_len);
    buf[code_len] = 0;
    if (msg_len) memcpy(buf + code_len + 1, msg, msg_len);
    buf[code_len + 1 + msg_len] = 0;
    napi_status st = fn(env, code_len ? buf : 0, buf + code_len + 1);
    free(buf);
    return st;
}
napi_status napi_create_int32(napi_env env, int32_t value, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, int32_t, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_int32");
    return fn(env, value, result);
}
napi_status napi_create_uint32(napi_env env, uint32_t value, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, uint32_t, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_uint32");
    return fn(env, value, result);
}
napi_status napi_create_double(napi_env env, double value, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, double, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_double");
    return fn(env, value, result);
}
napi_status napi_get_boolean(napi_env env, bool value, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, bool, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_boolean");
    return fn(env, value, result);
}
napi_status napi_get_undefined(napi_env env, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_undefined");
    return fn(env, result);
}
napi_status napi_get_value_int32(napi_env env, napi_value value, int32_t* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, int32_t*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_value_int32");
    return fn(env, value, result);
}
napi_status napi_get_value_uint32(napi_env env, napi_value value, uint32_t* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, uint32_t*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_value_uint32");
    return fn(env, value, result);
}
napi_status napi_get_value_double(napi_env env, napi_value value, double* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, double*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_value_double");
    return fn(env, value, result);
}
napi_status napi_get_value_bool(napi_env env, napi_value value, bool* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, bool*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_value_bool");
    return fn(env, value, result);
}
napi_status napi_typeof(napi_env env, napi_value value, int* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, int*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_typeof");
    return fn(env, value, result);
}
napi_status napi_get_array_length(napi_env env, napi_value value, uint32_t* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, uint32_t*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_array_length");
    return fn(env, value, result);
}
napi_status napi_get_element(napi_env env, napi_value object, uint32_t index, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, uint32_t, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_element");
    return fn(env, object, index, result);
}
napi_status napi_create_array_with_length(napi_env env, size_t length, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, size_t, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_array_with_length");
    return fn(env, length, result);
}
napi_status napi_set_element(napi_env env, napi_value object, uint32_t index, napi_value value) {
    typedef napi_status (*fn_t)(napi_env, napi_value, uint32_t, napi_value);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_set_element");
    return fn(env, object, index, value);
}
napi_status napi_get_null(napi_env env, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_null");
    return fn(env, result);
}

/* ---- value classification ------------------------------------------------ */

typedef napi_status (*is_fn_t)(napi_env, napi_value, bool*);

static napi_status blood_is(const char* name, is_fn_t* slot, napi_env env, napi_value value, bool* out) {
    if (!*slot) *slot = (is_fn_t)get_sym(name);
    if (!*slot) { *out = false; return 0; }
    return (*slot)(env, value, out);
}

/* Kinds reported to Blood. Keep in sync with `napi.KIND_*` in lib.blood. */
enum {
    BLOOD_KIND_UNDEFINED = 0,
    BLOOD_KIND_NULL = 1,
    BLOOD_KIND_BOOL = 2,
    BLOOD_KIND_NUMBER = 3,
    BLOOD_KIND_STRING = 4,
    BLOOD_KIND_BYTES = 5,
    BLOOD_KIND_ARRAY = 6,
    BLOOD_KIND_OBJECT = 7,
    BLOOD_KIND_OTHER = 8
};

napi_status blood_napi_value_kind(napi_env env, napi_value value, int32_t* out) {
    static is_fn_t is_array = 0, is_buffer = 0, is_typedarray = 0, is_arraybuffer = 0, is_dataview = 0;
    int type = 0;
    napi_status st = napi_typeof(env, value, &type);
    if (st != 0) return st;
    switch (type) {
        case 0: *out = BLOOD_KIND_UNDEFINED; return 0;
        case 1: *out = BLOOD_KIND_NULL; return 0;
        case 2: *out = BLOOD_KIND_BOOL; return 0;
        case 3: *out = BLOOD_KIND_NUMBER; return 0;
        case 4: *out = BLOOD_KIND_STRING; return 0;
        case 6: break;
        default: *out = BLOOD_KIND_OTHER; return 0;
    }
    bool yes = false;
    if ((st = blood_is("napi_is_array", &is_array, env, value, &yes)) != 0) return st;
    if (yes) { *out = BLOOD_KIND_ARRAY; return 0; }
    if ((st = blood_is("napi_is_buffer", &is_buffer, env, value, &yes)) != 0) return st;
    if (!yes && (st = blood_is("napi_is_typedarray", &is_typedarray, env, value, &yes)) != 0) return st;
    if (!yes && (st = blood_is("napi_is_arraybuffer", &is_arraybuffer, env, value, &yes)) != 0) return st;
    if (!yes && (st = blood_is("napi_is_dataview", &is_dataview, env, value, &yes)) != 0) return st;
    *out = yes ? BLOOD_KIND_BYTES : BLOOD_KIND_OBJECT;
    return 0;
}

/* ---- bytes: Buffer, TypedArray, DataView and ArrayBuffer ----------------- */

static size_t blood_typedarray_width(int type) {
    switch (type) {
        case 0: case 1: case 2: return 1;   /* int8, uint8, uint8 clamped */
        case 3: case 4: return 2;           /* int16, uint16 */
        case 5: case 6: case 7: return 4;   /* int32, uint32, float32 */
        case 8: case 9: case 10: return 8;  /* float64, bigint64, biguint64 */
        default: return 1;
    }
}

static napi_status blood_bytes_of(napi_env env, napi_value value, const uint8_t** data, size_t* len) {
    static is_fn_t is_buffer = 0, is_typedarray = 0, is_arraybuffer = 0, is_dataview = 0;
    bool yes = false;
    napi_status st;
    *data = 0;
    *len = 0;
    if ((st = blood_is("napi_is_buffer", &is_buffer, env, value, &yes)) != 0) return st;
    if (yes) {
        typedef napi_status (*fn_t)(napi_env, napi_value, void**, size_t*);
        static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_buffer_info");
        if (!fn) return 1;
        return fn(env, value, (void**)data, len);
    }
    if ((st = blood_is("napi_is_typedarray", &is_typedarray, env, value, &yes)) != 0) return st;
    if (yes) {
        typedef napi_status (*fn_t)(napi_env, napi_value, int*, size_t*, void**, napi_value*, size_t*);
        static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_typedarray_info");
        if (!fn) return 1;
        int type = 0;
        size_t count = 0;
        st = fn(env, value, &type, &count, (void**)data, 0, 0);
        if (st == 0) *len = count * blood_typedarray_width(type);
        return st;
    }
    if ((st = blood_is("napi_is_dataview", &is_dataview, env, value, &yes)) != 0) return st;
    if (yes) {
        typedef napi_status (*fn_t)(napi_env, napi_value, size_t*, void**, napi_value*, size_t*);
        static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_dataview_info");
        if (!fn) return 1;
        return fn(env, value, len, (void**)data, 0, 0);
    }
    if ((st = blood_is("napi_is_arraybuffer", &is_arraybuffer, env, value, &yes)) != 0) return st;
    if (yes) {
        typedef napi_status (*fn_t)(napi_env, napi_value, void**, size_t*);
        static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_arraybuffer_info");
        if (!fn) return 1;
        return fn(env, value, (void**)data, len);
    }
    return 1; /* napi_invalid_arg: not a byte container */
}

napi_status blood_napi_get_bytes_len(napi_env env, napi_value value, size_t* out_len) {
    const uint8_t* data = 0;
    return blood_bytes_of(env, value, &data, out_len);
}

/* Copies up to `cap` bytes of `value` into `buf`; `out_len` is the number copied. */
napi_status blood_napi_copy_bytes(napi_env env, napi_value value, uint8_t* buf, size_t cap, size_t* out_len) {
    const uint8_t* data = 0;
    size_t len = 0;
    napi_status st = blood_bytes_of(env, value, &data, &len);
    if (st != 0) return st;
    if (len > cap) len = cap;
    if (len && buf && data) memcpy(buf, data, len);
    if (out_len) *out_len = len;
    return 0;
}

/* Creates a Node.js Buffer holding a copy of `data`. */
napi_status blood_napi_create_buffer(napi_env env, const uint8_t* data, size_t len, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, size_t, const void*, void**, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_buffer_copy");
    if (!fn) return 1;
    return fn(env, len, len ? (const void*)data : (const void*)"", 0, result);
}

/* ---- plain objects ------------------------------------------------------- */

napi_status napi_create_object(napi_env env, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_create_object");
    return fn(env, result);
}
napi_status napi_get_property_names(napi_env env, napi_value object, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_property_names");
    return fn(env, object, result);
}
napi_status napi_get_property(napi_env env, napi_value object, napi_value key, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, napi_value, napi_value, napi_value*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_property");
    return fn(env, object, key, result);
}

/* ---- classes ------------------------------------------------------------- */

/*
 * A class keeps the Blood values of its instances in one growable store, a
 * single `std.hot` box created by the first construction. An instance is
 * named by its class and its index in that store, so the number of live
 * instances is bounded only by memory. Each environment that loads the addon
 * defines its own classes, hence its own stores.
 *
 * Blood cannot export a finalizer with the Node-API finalize signature for
 * every class, so the constructor callback doubles as the finalizer: the shim
 * calls it with a sentinel `env` and a `blood_finalize_req` in place of the
 * callback info. Generated constructors check `blood_napi_is_finalize` first.
 * The same route drops the store once the class and all its instances are
 * gone.
 */
typedef struct {
    napi_callback ctor;
    uint64_t store; /* 0 until the first instance */
    size_t refs;    /* the class itself, plus one per live instance */
} blood_class;

typedef struct {
    blood_class* cls;
    uint64_t index;
} blood_instance;

typedef struct {
    uint64_t store;
    uint64_t index;
    int32_t is_class;
} blood_finalize_req;

static char blood_finalize_sentinel;

int32_t blood_napi_is_finalize(napi_env env) {
    return env == (napi_env)&blood_finalize_sentinel ? 1 : 0;
}

uint64_t blood_napi_finalize_store(napi_callback_info info) {
    return info ? ((blood_finalize_req*)info)->store : 0;
}

uint64_t blood_napi_finalize_index(napi_callback_info info) {
    return info ? ((blood_finalize_req*)info)->index : 0;
}

int32_t blood_napi_finalize_is_class(napi_callback_info info) {
    return info ? ((blood_finalize_req*)info)->is_class : 0;
}

static void blood_class_release(blood_class* cls) {
    if (--cls->refs != 0) return;
    if (cls->store != 0 && cls->ctor) {
        blood_finalize_req req = { cls->store, 0, 1 };
        cls->ctor((napi_env)&blood_finalize_sentinel, (napi_callback_info)&req);
    }
    free(cls);
}

static void blood_instance_finalize(napi_env env, void* data, void* hint) {
    (void)env; (void)hint;
    blood_instance* inst = (blood_instance*)data;
    if (!inst) return;
    blood_class* cls = inst->cls;
    if (cls->store != 0 && cls->ctor) {
        blood_finalize_req req = { cls->store, inst->index, 0 };
        cls->ctor((napi_env)&blood_finalize_sentinel, (napi_callback_info)&req);
    }
    free(inst);
    blood_class_release(cls);
}

static void blood_class_finalize(napi_env env, void* data, void* hint) {
    (void)env; (void)hint;
    if (data) blood_class_release((blood_class*)data);
}

static napi_value blood_class_trampoline(napi_env env, napi_callback_info info) {
    typedef napi_status (*info_fn_t)(napi_env, napi_callback_info, size_t*, napi_value*, napi_value*, void**);
    static info_fn_t get_info = 0; if (!get_info) get_info = (info_fn_t)get_sym("napi_get_cb_info");
    size_t argc = 0;
    void* data = 0;
    if (!get_info || get_info(env, info, &argc, 0, 0, &data) != 0 || !data) return 0;
    return blood_call_checked(env, info, ((blood_class*)data)->ctor);
}

napi_status blood_napi_define_class(napi_env env, const char* name, size_t len, napi_callback ctor, napi_value* result) {
    typedef napi_status (*fn_t)(napi_env, const char*, size_t, napi_callback, void*, size_t, const void*, napi_value*);
    typedef napi_status (*fin_fn_t)(napi_env, napi_value, void*, void (*)(napi_env, void*, void*), void*, void*);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_define_class");
    static fin_fn_t add_finalizer = 0; if (!add_finalizer) add_finalizer = (fin_fn_t)get_sym("napi_add_finalizer");
    if (!fn) return 1;
    blood_class* cls = (blood_class*)malloc(sizeof(blood_class));
    if (!cls) return 9;
    cls->ctor = ctor;
    cls->store = 0;
    cls->refs = 1;
    napi_status st = fn(env, name, len, blood_class_trampoline, cls, 0, 0, result);
    if (st != 0) { free(cls); return st; }
    /* Without a finalizer the class record simply lives as long as the process. */
    if (add_finalizer) add_finalizer(env, *result, cls, blood_class_finalize, 0, 0);
    return 0;
}

napi_status blood_napi_define_method(napi_env env, napi_value class_value, const char* name, size_t len, napi_callback cb) {
    napi_value proto = 0;
    napi_value fn_value = 0;
    typedef napi_status (*get_fn_t)(napi_env, napi_value, const char*, napi_value*);
    static get_fn_t get = 0; if (!get) get = (get_fn_t)get_sym("napi_get_named_property");
    if (!get) return 1;
    napi_status st = get(env, class_value, "prototype", &proto);
    if (st != 0) return st;
    st = blood_napi_create_function(env, name, len, cb, 0, &fn_value);
    if (st != 0) return st;
    return blood_napi_set_named_property(env, proto, name, len, fn_value);
}

static napi_status blood_cb_this(napi_env env, napi_callback_info info, napi_value* this_value, void** data) {
    typedef napi_status (*fn_t)(napi_env, napi_callback_info, size_t*, napi_value*, napi_value*, void**);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_get_cb_info");
    size_t argc = 0;
    return fn(env, info, &argc, 0, this_value, data);
}

/* The store of the class being constructed, or 0 when it has none yet. */
uint64_t blood_napi_class_store(napi_env env, napi_callback_info info) {
    void* data = 0;
    if (blood_cb_this(env, info, 0, &data) != 0 || !data) return 0;
    return ((blood_class*)data)->store;
}

napi_status blood_napi_class_set_store(napi_env env, napi_callback_info info, uint64_t store) {
    void* data = 0;
    napi_status st = blood_cb_this(env, info, 0, &data);
    if (st != 0) return st;
    if (!data) return 1;
    ((blood_class*)data)->store = store;
    return 0;
}

/*
 * Attaches instance `index` of the class being constructed to `this` and
 * returns `this`. `result` is set before anything can fail: Blood traps on a
 * handle that is still null after the call, and the caller must get the
 * status instead so it can drop the value it just stored.
 */
napi_status blood_napi_wrap(napi_env env, napi_callback_info info, uint64_t index, napi_value* result) {
    typedef napi_status (*target_fn_t)(napi_env, napi_callback_info, napi_value*);
    typedef napi_status (*wrap_fn_t)(napi_env, napi_value, void*, void (*)(napi_env, void*, void*), void*, void*);
    static target_fn_t new_target = 0; if (!new_target) new_target = (target_fn_t)get_sym("napi_get_new_target");
    static wrap_fn_t wrap = 0; if (!wrap) wrap = (wrap_fn_t)get_sym("napi_wrap");
    napi_value this_value = 0;
    void* data = 0;
    napi_status st = blood_cb_this(env, info, &this_value, &data);
    if (result) *result = this_value ? this_value : (napi_value)info;
    if (st != 0) return st;
    if (!new_target || !wrap || !data) return 9; /* napi_generic_failure */
    napi_value target = 0;
    st = new_target(env, info, &target);
    if (st != 0) return st;
    if (!target) return 1; /* napi_invalid_arg: called without `new` */
    blood_instance* inst = (blood_instance*)malloc(sizeof(blood_instance));
    if (!inst) return 9;
    inst->cls = (blood_class*)data;
    inst->index = index;
    st = wrap(env, this_value, inst, blood_instance_finalize, 0, 0);
    if (st != 0) { free(inst); return st; }
    inst->cls->refs++;
    return 0;
}

/* Reads the instance attached to the `this` of a method call, as a token. */
napi_status blood_napi_unwrap(napi_env env, napi_callback_info info, uint64_t* out) {
    typedef napi_status (*fn_t)(napi_env, napi_value, void**);
    static fn_t fn = 0; if (!fn) fn = (fn_t)get_sym("napi_unwrap");
    if (!fn) return 1;
    napi_value this_value = 0;
    napi_status st = blood_cb_this(env, info, &this_value, 0);
    if (st != 0) return st;
    void* inst = 0;
    st = fn(env, this_value, &inst);
    if (st != 0) return st;
    if (!inst) return 1;
    *out = (uint64_t)(uintptr_t)inst;
    return 0;
}

uint64_t blood_napi_instance_store(uint64_t token) {
    blood_instance* inst = (blood_instance*)(uintptr_t)token;
    return inst ? inst->cls->store : 0;
}

uint64_t blood_napi_instance_index(uint64_t token) {
    blood_instance* inst = (blood_instance*)(uintptr_t)token;
    return inst ? inst->index : 0;
}

/* ---- async functions ------------------------------------------------------ */

/*
 * A `@derive(napi.Async)` callback is called three times for one JavaScript
 * call. From JavaScript it copies its arguments into a job, a shared
 * `std.hot` box, and asks for the work to be queued. On a thread of the libuv
 * pool the shim calls it again with a sentinel `env` and a `blood_async_req`
 * in place of the callback info, and it runs the function. Back on the
 * JavaScript thread the shim calls it a third time, and it settles the
 * promise. `blood_napi_async_phase` tells the three apart.
 */
enum {
    BLOOD_ASYNC_CALL = 0,
    BLOOD_ASYNC_RUN = 1,
    BLOOD_ASYNC_SETTLE = 2,
    BLOOD_ASYNC_DISCARD = 3
};

typedef struct {
    napi_callback cb;
    uint64_t job;
    void* work;
    void* deferred;
    napi_env env; /* only while settling */
    int32_t phase;
    int32_t settled;
    int32_t trapped;
    char trap_msg[256];
} blood_async_req;

static char blood_async_sentinel;

int32_t blood_napi_async_phase(napi_env env, napi_callback_info info) {
    if (env != (napi_env)&blood_async_sentinel) return BLOOD_ASYNC_CALL;
    return info ? ((blood_async_req*)info)->phase : BLOOD_ASYNC_CALL;
}

/* Whether the callback is being run to settle the promise, not only to drop the job. */
int32_t blood_napi_async_settles(napi_callback_info info) {
    return info && ((blood_async_req*)info)->phase == BLOOD_ASYNC_SETTLE ? 1 : 0;
}

uint64_t blood_napi_async_job(napi_callback_info info) {
    return info ? ((blood_async_req*)info)->job : 0;
}

uint64_t blood_napi_async_env(napi_callback_info info) {
    return info ? (uint64_t)(uintptr_t)((blood_async_req*)info)->env : 0;
}

static void blood_async_reject_with(napi_env env, blood_async_req* req, const char* code, size_t code_len, const char* msg, size_t msg_len) {
    typedef napi_status (*error_fn_t)(napi_env, napi_value, napi_value, napi_value*);
    typedef napi_status (*settle_fn_t)(napi_env, void*, napi_value);
    static error_fn_t create_error = 0; if (!create_error) create_error = (error_fn_t)get_sym("napi_create_error");
    static settle_fn_t reject = 0; if (!reject) reject = (settle_fn_t)get_sym("napi_reject_deferred");
    if (req->settled || !create_error || !reject) return;
    napi_value code_value = 0;
    napi_value msg_value = 0;
    napi_value error = 0;
    if (code_len && napi_create_string_utf8(env, code, code_len, &code_value) != 0) code_value = 0;
    if (napi_create_string_utf8(env, msg, msg_len, &msg_value) != 0) return;
    if (create_error(env, code_value, msg_value, &error) != 0) return;
    if (reject(env, req->deferred, error) == 0) req->settled = 1;
}

napi_status blood_napi_async_resolve(napi_callback_info info, napi_value value) {
    typedef napi_status (*settle_fn_t)(napi_env, void*, napi_value);
    static settle_fn_t resolve = 0; if (!resolve) resolve = (settle_fn_t)get_sym("napi_resolve_deferred");
    blood_async_req* req = (blood_async_req*)info;
    if (!req || !resolve || req->settled) return 1;
    napi_status st = resolve(req->env, req->deferred, value);
    if (st == 0) req->settled = 1;
    return st;
}

napi_status blood_napi_async_reject(napi_callback_info info, const char* code, size_t code_len, const char* msg, size_t msg_len) {
    blood_async_req* req = (blood_async_req*)info;
    if (!req) return 1;
    blood_async_reject_with(req->env, req, code, code_len, msg, msg_len);
    return req->settled ? 0 : 9;
}

static void blood_async_note_trap(blood_async_req* req) {
#ifndef __wasm__
    if (blood_last_trap_code() == 0) return;
    const char* msg = blood_last_trap_msg();
    if (!msg || !msg[0]) msg = "Blood native function trapped";
    size_t len = strlen(msg);
    if (len >= sizeof(req->trap_msg)) len = sizeof(req->trap_msg) - 1;
    memcpy(req->trap_msg, msg, len);
    req->trap_msg[len] = 0;
    req->trapped = 1;
#else
    (void)req;
#endif
}

static void blood_async_execute(napi_env env, void* data) {
    (void)env;
    blood_async_req* req = (blood_async_req*)data;
    req->phase = BLOOD_ASYNC_RUN;
    req->cb((napi_env)&blood_async_sentinel, (napi_callback_info)req);
    blood_async_note_trap(req);
}

static void blood_async_complete(napi_env env, napi_status status, void* data) {
    typedef napi_status (*delete_fn_t)(napi_env, void*);
    static delete_fn_t delete_work = 0; if (!delete_work) delete_work = (delete_fn_t)get_sym("napi_delete_async_work");
    blood_async_req* req = (blood_async_req*)data;
    req->env = env;
    if (status != 0 && !req->trapped) {
        static const char cancelled[] = "the work was cancelled";
        blood_async_reject_with(env, req, "ERR_BLOOD_CANCELLED", 19, cancelled, sizeof(cancelled) - 1);
    }
    if (req->trapped) {
        blood_async_reject_with(env, req, "ERR_BLOOD_TRAP", 14, req->trap_msg, strlen(req->trap_msg));
    }
    /* Settles the promise, or only drops the job when it is settled already. */
    req->phase = req->settled ? BLOOD_ASYNC_DISCARD : BLOOD_ASYNC_SETTLE;
    req->trapped = 0;
    req->cb((napi_env)&blood_async_sentinel, (napi_callback_info)req);
    blood_async_note_trap(req);
    if (req->trapped) {
        blood_async_reject_with(env, req, "ERR_BLOOD_TRAP", 14, req->trap_msg, strlen(req->trap_msg));
    }
    if (!req->settled) {
        static const char failed[] = "Blood native function failed";
        blood_async_reject_with(env, req, "ERR_BLOOD", 9, failed, sizeof(failed) - 1);
    }
    if (delete_work && req->work) delete_work(env, req->work);
    free(req);
}

/*
 * Queues the work of the async function being called and returns its promise
 * in `result`. `job` is the shared box holding the copied arguments.
 */
napi_status blood_napi_async_start(napi_env env, napi_callback_info info, uint64_t job, napi_value* result) {
    typedef napi_status (*info_fn_t)(napi_env, napi_callback_info, size_t*, napi_value*, napi_value*, void**);
    typedef napi_status (*promise_fn_t)(napi_env, void**, napi_value*);
    typedef napi_status (*create_fn_t)(napi_env, napi_value, napi_value, void (*)(napi_env, void*), void (*)(napi_env, napi_status, void*), void*, void**);
    typedef napi_status (*queue_fn_t)(napi_env, void*);
    typedef napi_status (*delete_fn_t)(napi_env, void*);
    static info_fn_t get_info = 0; if (!get_info) get_info = (info_fn_t)get_sym("napi_get_cb_info");
    static promise_fn_t create_promise = 0; if (!create_promise) create_promise = (promise_fn_t)get_sym("napi_create_promise");
    static create_fn_t create_work = 0; if (!create_work) create_work = (create_fn_t)get_sym("napi_create_async_work");
    static queue_fn_t queue_work = 0; if (!queue_work) queue_work = (queue_fn_t)get_sym("napi_queue_async_work");
    static delete_fn_t delete_work = 0; if (!delete_work) delete_work = (delete_fn_t)get_sym("napi_delete_async_work");
    /* Blood traps on a handle that is still null after the call. */
    if (result) *result = (napi_value)info;
    if (!get_info || !create_promise || !create_work || !queue_work) return 9;
    size_t argc = 0;
    void* data = 0;
    napi_status st = get_info(env, info, &argc, 0, 0, &data);
    if (st != 0) return st;
    if (!data) return 9;
    blood_async_req* req = (blood_async_req*)calloc(1, sizeof(blood_async_req));
    if (!req) return 9;
    req->cb = (napi_callback)data;
    req->job = job;
    napi_value promise = 0;
    napi_value name = 0;
    st = create_promise(env, &req->deferred, &promise);
    if (st == 0) st = napi_create_string_utf8(env, "napi-blood", 10, &name);
    if (st == 0) st = create_work(env, 0, name, blood_async_execute, blood_async_complete, req, &req->work);
    if (st != 0) { free(req); return st; }
    st = queue_work(env, req->work);
    if (st != 0) {
        if (delete_work) delete_work(env, req->work);
        free(req);
        return st;
    }
    if (result) *result = promise;
    return 0;
}
