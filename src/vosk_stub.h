/*
 * Stub Vosk API when libvosk is not linked (build without Vosk).
 * Plugin will build; set VOSK_ROOT and rebuild with real Vosk for recognition.
 */
#ifndef AUDIO_CENSOR_VOSK_STUB_H
#define AUDIO_CENSOR_VOSK_STUB_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VoskModel VoskModel;
typedef struct VoskRecognizer VoskRecognizer;

VoskModel *vosk_model_new(const char *model_path);
void vosk_model_free(VoskModel *model);
VoskRecognizer *vosk_recognizer_new(VoskModel *model, float sample_rate);
void vosk_recognizer_free(VoskRecognizer *recognizer);
int vosk_recognizer_accept_waveform(VoskRecognizer *recognizer, const char *data, int length);
const char *vosk_recognizer_result(VoskRecognizer *recognizer);

#ifdef __cplusplus
}
#endif

#endif
