/*
    KZFramework
    Copyright (C) Benjamín Gajardo

    This file is part of KZFramework.

    KZFramework is free software: you can redistribute it and/or modify it under the terms of
    the GNU Lesser General Public License as published by the Free Software Foundation, either
    version 3 of the License, or (at your option) any later version.

    KZFramework is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
    without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
    See the GNU Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public License along with KZFramework.
    If not, see <https://www.gnu.org/licenses/>.
*/

#include <string>

#include "sounds.h"
#include "files.h"

CKZSounds KZSounds;

bool CKZSounds::Init()
{
    if(!MIX_Init())
    {
        SDL_Log("ERROR INIT SDL_MIXER: %s\n", SDL_GetError());
        return false;
    }

    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.freq = 22050;
    spec.format = SDL_AUDIO_S16;
    spec.channels = MAX_PLAYING_SOUNDS;

    pMainMixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);

    if(!pMainMixer)
    {
        SDL_Log("ERROR INIT SDL_MIXER: %s\n", SDL_GetError());
        return false;
    }

    return true;
}

void CKZSounds::Destroy()
{
    BGMusic.Reset();

    for(auto &playingsound : PlayingSounds)
    {
        playingsound.Reset();
    }

    for(auto &sound : LoadedSounds)
    {
        MIX_DestroyAudio(sound.second);
    }
    LoadedSounds.clear();

    MIX_DestroyMixer(pMainMixer);

    MIX_Quit();
}

unsigned int CKZSounds::LoadAudio(unsigned int snd, bool predecode, const char * psndname)
{
    if(LoadedSounds.find(snd) != LoadedSounds.end())
        return snd;

    std::string filename;

    //try mp3
    if(psndname)
    {
        filename = KZFiles.GetBasePath() + "data/audios/" + psndname + ".mp3";
    }
    else
    {
        filename = KZFiles.GetBasePath() + "data/audios/" + std::to_string(snd) + ".mp3";
    }

    MIX_Audio * pSnd = MIX_LoadAudio(pMainMixer, filename.c_str(), predecode);

    if(pSnd)
        goto onsuccess;

    //try wav
    if(psndname)
    {
        filename = KZFiles.GetBasePath() + "data/audios/" + psndname + ".wav";
    }
    else
    {
        filename = KZFiles.GetBasePath() + "data/audios/" + std::to_string(snd) + ".wav";
    }

    pSnd = MIX_LoadAudio(pMainMixer, filename.c_str(), predecode);

    if(pSnd)
        goto onsuccess;

    SDL_Log("ERROR: Could not load audio %d %s!\n", snd, filename.c_str());

    //0 on error
    return 0;

    onsuccess:
    {
        LoadedSounds[snd] = pSnd;
        return snd;
    }
}

bool CKZSounds::IsSoundSlotBusy(unsigned int snd)
{
    return LoadedSounds.find(snd) != LoadedSounds.end();
}

bool CKZSounds::PlayAudio(unsigned int snd, bool loop, float volume)
{
    if(LoadedSounds.find(snd) == LoadedSounds.end())
    {
        SDL_Log("ERROR: Audio %d is not loaded!\n", snd);
        return false;
    }

    int bestchannel = -1;

    //dont play if there is the same sound playing in this lapse
    Uint32 Lapse = 30;
    int AllowedInstances = 1;

    Uint64 currenttime = SDL_GetTicks();

    // Try to find free channel
    for (int i = 0; i < MAX_PLAYING_SOUNDS; i++)
    {
        if (!PlayingSounds[i].IsPlaying())
        {
            bestchannel = i;
        }
 
        if (PlayingSounds[i].GetSoundID() == snd)
        {
            if(currenttime < PlayingSounds[i].GetStartTime() + Lapse)
            {
                //Same sound already just started playing, dont overlap
                //but check for allowed instances first
                AllowedInstances--;
                if(!AllowedInstances)
                    return false;
                else
                    continue;
            }

            bestchannel = i;
            break;
        }
    }
    
    if (bestchannel == -1)
        return false;

    PlayingSounds[bestchannel].Reset();

    PlayingSounds[bestchannel].pTrack = MIX_CreateTrack(pMainMixer);
    if(!(PlayingSounds[bestchannel].pTrack && MIX_SetTrackAudio(PlayingSounds[bestchannel].pTrack, LoadedSounds[snd])))
    {
        SDL_Log("ERROR: Could not play sound %d!! %s\n", snd, SDL_GetError());
        return false;
    }

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetNumberProperty(props, MIX_PROP_PLAY_LOOPS_NUMBER, loop ? -1 : 0);
    MIX_SetTrackGain(PlayingSounds[bestchannel].pTrack, volume);
    MIX_PlayTrack(PlayingSounds[bestchannel].pTrack, props);
    PlayingSounds[bestchannel].SoundID = snd;
    PlayingSounds[bestchannel].StartTime = currenttime;
    PlayingSounds[bestchannel].Volume = volume;

    return true;
}

void CKZSounds::SetPlayingAudioVolume(unsigned int snd, float volume)
{
    for(auto &playingsound : PlayingSounds)
    {
        if(playingsound.GetSoundID() == snd)
        {
            if(playingsound.pTrack)
            {
                MIX_SetTrackGain(playingsound.pTrack, volume);
            }
            break;
        }
    }
}

void CKZSounds::StopAudio(unsigned int snd)
{
    for(auto &playingsound : PlayingSounds)
    {
        if(playingsound.GetSoundID() == snd)
        {
            playingsound.Reset();
            break;
        }
    }
}

void CKZSounds::UnloadAllSounds()
{
    for(auto &playingsound : PlayingSounds)
    {
        playingsound.Reset();
    }

    for(auto &sound : LoadedSounds)
    {
        MIX_DestroyAudio(sound.second);
    }
    LoadedSounds.clear();
}

void CKZSounds::UnloadSound(unsigned int snd)
{
    if(LoadedSounds.find(snd) == LoadedSounds.end())
    {
        return;
    }
    MIX_DestroyAudio(LoadedSounds[snd]);
    LoadedSounds.erase(snd);
}

void CKZSounds::SSoundState::Reset()
{
    if(pTrack)
    {
        MIX_DestroyTrack(pTrack);
        pTrack = nullptr;
    }

    SoundID = 0;
    StartTime = 0;
}
