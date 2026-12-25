#ifndef SCORE_TYPES_H
#define SCORE_TYPES_H

#include <stdbool.h>
#include <stddef.h>

typedef enum
{
    SCORES_IDLE,
    SCORES_LOADING,
    SCORES_READY,
    SCORES_ERROR,
    SCORES_EMPTY
} ScoreLoadState;

typedef enum
{
    SCORE_ERROR_NONE,
    SCORE_ERROR_LOAD
} ScoreLoadError;


typedef enum
{
    SCORE_FILE_OK,
    SCORE_FILE_MISSING,
    SCORE_FILE_ERROR
} ScoreFileResult;

#endif
