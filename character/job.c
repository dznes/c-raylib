#include "job.h"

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
    if (sheet.width % JOB_SHEET_COLUMNS != 0 ||
        sheet.height % JOB_SHEET_ROWS != 0) {
      TraceLog(LOG_WARNING,
               "JOB: %s is %d x %d pixels, which doesn't divide into %d x %d "
               "frames: not used",
               path, sheet.width, sheet.height, JOB_SHEET_COLUMNS,
               JOB_SHEET_ROWS);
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

void Job_UnloadSheets(JobSheets *jobs) {
  for (int job = 0; job < JOB_COUNT; job++) {
    if (jobs->sheets[job].id != 0)
      UnloadTexture(jobs->sheets[job]);
    jobs->sheets[job] = (Texture2D){0};
  }
}
