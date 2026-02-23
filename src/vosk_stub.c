/*
 * Stub implementations for Vosk API when building without libvosk.
 */
#include "vosk_stub.h"

VoskModel *vosk_model_new(const char *model_path)
{
    (void)model_path;
    return NULL;
}

void vosk_model_free(VoskModel *model)
{
    (void)model;
}

VoskRecognizer *vosk_recognizer_new(VoskModel *model, float sample_rate)
{
    (void)model;
    (void)sample_rate;
    return NULL;
}

void vosk_recognizer_free(VoskRecognizer *recognizer)
{
    (void)recognizer;
}

int vosk_recognizer_accept_waveform(VoskRecognizer *recognizer, const char *data, int length)
{
    (void)recognizer;
    (void)data;
    (void)length;
    return 0;
}

const char *vosk_recognizer_result(VoskRecognizer *recognizer)
{
    (void)recognizer;
    return "";
}
