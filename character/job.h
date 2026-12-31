#ifndef JOB_H
#define JOB_H

#include "raylib.h"

#include "stats.h"

// What a job looks like: every job (JobId, in stats.h) can have a sprite
// sheet of its own, which the player wears while it has that job. The
// numbers of a job, its HP and SP, are in stats.c; this file is only about
// pictures, so that stats.c stays free of raylib.
//
// A job's sheet is the file JOB_SHEET_DIRECTORY/<name>.png, the name being
// the job's in lower case: novice.png, swordman.png, mage.png and so on. A
// job without a file has no sheet, and the player keeps the one it has.
//
// A sheet is laid out like the player's own (see player.c):
// JOB_SHEET_ROWS rows, one per direction (down, down and sideways, sideways,
// up and sideways, up; facing left is the sheet mirrored), and
// JOB_SHEET_COLUMNS columns, one per frame: 1 standing, 8 walking, 3 hurt,
// 8 attacking, 8 rolling. Every frame is the same size. For the weapon to
// sit in the hand, the frames have to be JOB_SHEET_FRAME_SIZE pixels each
// way and the body drawn where the player's own sheet has it: the hand
// positions in weapon.c are measured on that.

// From the directory of the program, which is next to this one
#define JOB_SHEET_DIRECTORY "../character/resources/jobs"
#define JOB_SHEET_COLUMNS 28
#define JOB_SHEET_ROWS 5
#define JOB_SHEET_FRAME_SIZE 192

// The sheets of all jobs. Treat the fields as read-only outside job.c.
typedef struct {
  Texture2D sheets[JOB_COUNT]; // id 0 = the job has none
} JobSheets;

// The file a job's sheet is read from. The text is only good until the
// next call of this or of raylib's TextFormat.
const char *Job_SheetPath(JobId job);

// Loads the sheet of every job that has a file. A file that can't be cut
// into JOB_SHEET_COLUMNS x JOB_SHEET_ROWS equal frames is left out, with a
// warning in the log. Call after InitWindow.
JobSheets Job_LoadSheets(void);

// Whether a job has a sheet of its own.
bool Job_HasSheet(const JobSheets *jobs, JobId job);

// The sheet of a job; its id is 0 if the job has none. The texture belongs
// to jobs: don't unload it.
Texture2D Job_Sheet(const JobSheets *jobs, JobId job);

// Frees every sheet. Call before CloseWindow, and after whatever draws with
// them has stopped.
void Job_UnloadSheets(JobSheets *jobs);

#endif // JOB_H
