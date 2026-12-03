/*+===================================================================
  File:      host_speech.h

  Summary:   Host speech synthesis. Native objects never enter Macintosh memory. ifndef RSYS_HOST_SPEECH_H

  Classes:   None.

  Functions: Interface declarations and inline definitions; see the declarations below.

  Origin:    Existing repository source in executor/src/include/rsys; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Host speech synthesis. Native objects never enter Macintosh memory. */
#ifndef RSYS_HOST_SPEECH_H
#define RSYS_HOST_SPEECH_H
#include <stddef.h>
#include <stdint.h>

typedef struct host_speech_channel host_speech_channel;

typedef struct {
    int busy, paused;
    unsigned position, length;
} host_speech_status;

int host_speech_voice_count(void);
int host_speech_voice_name(unsigned index, char* name, size_t capacity);
host_speech_channel* host_speech_open(unsigned index);
void host_speech_close(host_speech_channel* channel);
int host_speech_speak(host_speech_channel* channel, const char* text, size_t length);
int host_speech_queue(host_speech_channel* channel, const char* text, size_t length);
int host_speech_stop(host_speech_channel* channel);
int host_speech_pause(host_speech_channel* channel);
int host_speech_resume(host_speech_channel* channel);
int host_speech_get_status(host_speech_channel* channel, host_speech_status* status);
int host_speech_set_pitch(host_speech_channel* channel, int semitones);
int host_speech_set_rate(host_speech_channel* channel, int rate);
int host_speech_set_volume(host_speech_channel* channel, unsigned volume);
int host_speech_output_file(host_speech_channel* channel, const char* path);
int host_speech_use_dictionary(host_speech_channel* channel, const void* reference, size_t length);
int host_speech_phonemes(host_speech_channel* channel, const char* text, size_t length, char** output,
                         size_t* output_length);
typedef struct host_speech_recognition host_speech_recognition;
typedef enum {
    host_recognition_none,
    host_recognition_begin,
    host_recognition_match,
    host_recognition_rejected,
    host_recognition_end,
    host_recognition_failed
} host_recognition_event;

host_speech_recognition* host_recognition_open(const int16_t* pcm, size_t samples);
void host_recognition_close(host_speech_recognition* recognition);
void* host_recognition_rule(host_speech_recognition* recognition, uint32_t token, int root);
void* host_recognition_state(host_speech_recognition* recognition, void* initial);
int host_recognition_word(host_speech_recognition* recognition, void* from, void* to, const char* text, size_t length);
int host_recognition_link(host_speech_recognition* recognition, void* from, void* to, void* rule);
int host_recognition_start(host_speech_recognition* recognition, uint32_t top_rule);
unsigned host_recognition_input_volume(const host_speech_recognition* recognition);
host_recognition_event host_recognition_next(host_speech_recognition* recognition, char** recognized_text,
                                             size_t* recognized_length);
void host_speech_shutdown(void);
#endif
