#pragma once

// Exit status shared by the standalone prompt player and its caller.
enum class VoicePlayerStatus
{
  InvalidArguments = 1,
  InvalidRecording = 2,
  AudioUnavailable = 3
};
