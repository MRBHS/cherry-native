#pragma once
#include "hle.h"

typedef struct aud_renderer aud_renderer;
typedef enum { AUD_NONE, AUD_MANAGER, AUD_RENDERER, AUD_DEVICE } aud_kind;
typedef struct { aud_kind kind; aud_renderer *renderer; } aud_object;
typedef struct { uint64_t addr, size; } aud_buffer;
typedef struct {
    const uint8_t *raw;
    size_t size;
    aud_buffer input, output;
    unsigned copies;
} aud_request;
typedef struct {
    uint64_t value;
    uint32_t value_size, copy;
    aud_object child;
} aud_reply;

enum {
    AUD_FAILED = 0x499, AUD_SMALL_WORK = 0x899, AUD_BAD_UPDATE = 0x5299,
    AUD_BAD_ADDRESS = 0x5499, AUD_BAD_GRAPH = 0x5699, AUD_UNSUPPORTED = 0x40299,
    SF_UNKNOWN_COMMAND = (221 << 9) | 10, SF_NO_OBJECT = (261 << 9) | 10
};
#define AUD_BUILTIN_SPEAKER "AudioBuiltInSpeakerOutput"
extern _Atomic float dm_audio_device_volume;
void aud_service_close_event(uint32_t handle);
size_t ar_service_work_size(const uint8_t *param);
Result aud_service_command(aud_object object, unsigned cmd, const aud_request *req, aud_reply *reply);
void aud_service_close(aud_object object);
