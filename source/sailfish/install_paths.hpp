#pragma once

// Keep installed locations independent of the Qt settings and account identity.
#ifndef SAILFISH_APP_NAME
#define SAILFISH_APP_NAME "atlasfish"
#endif

#define ATLASFISH_DATA_DIR "/usr/share/" SAILFISH_APP_NAME

#ifndef ATLASFISH_VOICE_EXEC_DIR
#define ATLASFISH_VOICE_EXEC_DIR "/usr/bin"
#endif
