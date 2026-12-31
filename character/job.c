#include "job.h"

#include <stddef.h>

#include "job_holds.h" // JOB_HOLDS, written by tools/make_job_sheets.py

static bool IsJob(JobId job) { return job >= 0 && job < JOB_COUNT; }

const char *Job_SheetPath(JobId job) {
  // TextToLower and TextFormat each answer in a buffer of their own
  return TextFormat("%s/%s.png", JOB_SHEET_DIRECTORY,
                    TextToLower(Stats_JobName(job)));
}

JobSheets Job_LoadSheets(void) {
  JobSheets jobs = {0};

  for (int job = 0; job < JOB_COUNT; job++) {
    const char *path = Job_SheetPath((JobId)job);
    // Most jobs may have no file: that is not worth a warning from raylib
    if (!FileExists(path))
      continue;

    Texture2D sheet = LoadTexture(path);
    if (sheet.id == 0)
      continue;

    // A sheet of another shape would show slices of several frames at once
    int frameSize = sheet.width / JOB_SHEET_COLUMNS;
    if (sheet.width % JOB_SHEET_COLUMNS != 0 ||
        (sheet.height != frameSize * JOB_SHEET_ROWS &&
         sheet.height != frameSize * JOB_SHEET_ROWS * 2)) {
      TraceLog(LOG_WARNING,
               "JOB: %s is %d x %d pixels, which isn't %d columns and %d or "
               "%d rows of square frames: not used",
               path, sheet.width, sheet.height, JOB_SHEET_COLUMNS,
               JOB_SHEET_ROWS, JOB_SHEET_ROWS * 2);
      UnloadTexture(sheet);
      continue;
    }

    jobs.sheets[job] = sheet;
  }

  return jobs;
}

bool Job_HasSheet(const JobSheets *jobs, JobId job) {
  return IsJob(job) && jobs->sheets[job].id != 0;
}

Texture2D Job_Sheet(const JobSheets *jobs, JobId job) {
  return IsJob(job) ? jobs->sheets[job] : (Texture2D){0};
}

const WeaponHolds *Job_WeaponHolds(const JobSheets *jobs, JobId job) {
  return Job_HasSheet(jobs, job) ? &JOB_HOLDS[job] : NULL;
}

void Job_UnloadSheets(JobSheets *jobs) {
  for (int job = 0; job < JOB_COUNT; job++) {
    if (jobs->sheets[job].id != 0)
      UnloadTexture(jobs->sheets[job]);
    jobs->sheets[job] = (Texture2D){0};
  }
}
