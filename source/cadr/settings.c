// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   The settings, and keeping them in a file on the storage.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is cadr.cfg : a line for each, its name and value. A line that isn't known, or a value that
//      can't be, is ignored. It is written when the menu closes, if something was changed. The command
//      line's options are used after it is read. (From the BBC emulator's settings.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "cadr_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define DIRECTORY       "/"
#define FILE_NAME       "/cadr.cfg"
#else
#define DIRECTORY       "/software/cadr"
#define FILE_NAME       "/software/cadr/cadr.cfg"                                   // The rest of the card is for other things.
#endif
#define FILE_SIZE       (1024)                                                      // The most that is read

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "colours",0,COLOURS - 1,VIDGetColours,VIDSetColours },
    { "turbo",0,1,MCHGetTurbo,MCHSetTurbo }
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read the file.
 *
 * @return     false if there is none.
 */
static bool _Read(char *data) {
    const int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    return true;
}

static void _Set(const char *name,int number) {
    for (int i = 0;i < SETTINGS;i++)
        if (strcmp(name,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
}

/**
 * @brief      Read the settings, if there are any, and put the disk in : the one they say, or the first that is
 *             found. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    bool hasDisk = false;
    if (_Read(data)) {
        for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
            char *value = strchr(line,' ');
            if (value == NULL) continue;
            *value++ = '\0';
            if (strcmp(line,"disk") == 0) {
                hasDisk = DSKInsert((strcmp(value,"-") == 0) ? "" : value);
                if (!hasDisk) LOG("There is no %s",value);
            }
            _Set(line,atoi(value));
        }
    }
    char name[FS_MAXFILENAMESIZE+1];
    if (!hasDisk && !(DSKFind(name,sizeof(name)) && DSKInsert(name))) LOG("There is no disk");
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    size += snprintf(data + size,sizeof(data) - size,"disk %s\n",DSKWhere()[0] ? DSKWhere() : "-");
    if (size >= (int)sizeof(data)) return false;
    if (STGIsAvailable()) FSCreateDirectory("/software"),FSCreateDirectory(DIRECTORY); // A new card hasn't got it.
    const int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    const bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
