/*
 * Copyright (C) 2025 Audio Censor Plugin Contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "audio-censor-filter.h"
#include "version.h"

#include <obs-module.h>
#include <obs-frontend-api.h>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("audio-censor-plugin", "en-US")
OBS_MODULE_AUTHOR("Audio Censor Plugin Contributors");

namespace {

const char* audio_censor_filter_get_name(void* /*typeData*/)
{
    return audio_censor::AudioCensorFilter::getName();
}

void* audio_censor_filter_create(obs_data_t* settings, obs_source_t* source)
{
    return new audio_censor::AudioCensorFilter(source);
}

void audio_censor_filter_destroy(void* data)
{
    delete static_cast<audio_censor::AudioCensorFilter*>(data);
}

void audio_censor_filter_update(void* data, obs_data_t* settings)
{
    auto* filter = static_cast<audio_censor::AudioCensorFilter*>(data);
    filter->update(settings);
}

obs_properties_t* audio_censor_filter_properties(void* data)
{
    return audio_censor::AudioCensorFilter::createProperties(data);
}

void audio_censor_filter_get_defaults(obs_data_t* settings)
{
    audio_censor::AudioCensorFilter::getDefaults(settings);
}

struct obs_audio_data* audio_censor_filter_audio(void* data, struct obs_audio_data* audio)
{
    auto* filter = static_cast<audio_censor::AudioCensorFilter*>(data);
    filter->processAudio(audio);
    return audio;
}

void audio_censor_tools_menu_callback(void* /*param*/)
{
    audio_censor::AudioCensorFilter::showSettingsDialogStatic();
}

} // namespace

bool obs_module_load(void)
{
    struct obs_source_info si = {};
    si.id = audio_censor::AudioCensorFilter::getId();
    si.type = OBS_SOURCE_TYPE_FILTER;
    si.output_flags = OBS_SOURCE_AUDIO;
    si.get_name = audio_censor_filter_get_name;
    si.create = audio_censor_filter_create;
    si.destroy = audio_censor_filter_destroy;
    si.update = audio_censor_filter_update;
    si.get_defaults = audio_censor_filter_get_defaults;
    si.get_properties = audio_censor_filter_properties;
    si.filter_audio = audio_censor_filter_audio;

    obs_register_source(&si);

    obs_frontend_add_tools_menu_item("Audio Censor", audio_censor_tools_menu_callback, nullptr);

    blog(LOG_INFO, "[Audio Censor] Module loaded, version %s", AUDIO_CENSOR_VERSION_STRING);
    return true;
}

void obs_module_unload(void)
{
    audio_censor::AudioCensorFilter::releaseGlobalState();
    blog(LOG_INFO, "[Audio Censor] Module unloaded");
}
