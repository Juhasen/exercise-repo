@echo off
rem act.cmd - start a workshop act in the right directory.
rem
rem   act.cmd N          start a fresh Claude Code session with /act-N (N = 1..7)
rem   act.cmd N backup   switch to the reference state after act N on a new
rem                      branch and resume the recorded session if there is one
rem
rem Acts 1-5 and 7 run with Edit and Write blocked for src/ and tests/:
rem in those acts people accept, reject and ask; they do not write code.

setlocal
cd /d "%~dp0"

set ACT=%~1
set MODE=%~2

if "%ACT%"=="" goto usage
if "%ACT%"=="1" goto valid
if "%ACT%"=="2" goto valid
if "%ACT%"=="3" goto valid
if "%ACT%"=="4" goto valid
if "%ACT%"=="5" goto valid
if "%ACT%"=="6" goto valid
if "%ACT%"=="7" goto valid
echo act.cmd: unknown act "%ACT%". Use a number from 1 to 7.
goto usage

:valid
where claude >nul 2>nul
if errorlevel 1 (
    echo act.cmd: "claude" is not on PATH. Install Claude Code or open the terminal you use for it.
    exit /b 1
)
if /i "%MODE%"=="backup" goto backup
if not "%MODE%"=="" goto usage

if "%ACT%"=="6" (
    claude "/act-6" --permission-mode acceptEdits
) else (
    claude "/act-%ACT%" --permission-mode acceptEdits --disallowedTools "Edit(src/**)" "Write(src/**)" "Edit(tests/**)" "Write(tests/**)"
)
exit /b %ERRORLEVEL%

:backup
git rev-parse -q --verify "refs/tags/backup/act-%ACT%" >nul 2>nul
if errorlevel 1 (
    echo act.cmd: fetching tag backup/act-%ACT% from origin ...
    git fetch origin "refs/tags/backup/act-%ACT%:refs/tags/backup/act-%ACT%"
    if errorlevel 1 (
        echo act.cmd: tag backup/act-%ACT% is not published yet. Ask the instructor.
        exit /b 1
    )
)
git rev-parse -q --verify "refs/heads/act-%ACT%-backup" >nul 2>nul
if errorlevel 1 (
    git switch -c "act-%ACT%-backup" "backup/act-%ACT%"
) else (
    git switch "act-%ACT%-backup"
)
if errorlevel 1 (
    echo act.cmd: git refused to switch, see the message above. Commit your work first.
    exit /b 1
)
echo act.cmd: now on branch act-%ACT%-backup with the reference state after act %ACT%.
if not defined FWPE_SESSIONS goto nosession
if not exist "%FWPE_SESSIONS%\act-%ACT%.jsonl" goto nosession
if "%ACT%"=="6" (
    claude --resume "%FWPE_SESSIONS%\act-%ACT%.jsonl" --fork-session --permission-mode acceptEdits
) else (
    claude --resume "%FWPE_SESSIONS%\act-%ACT%.jsonl" --fork-session --permission-mode acceptEdits --disallowedTools "Edit(src/**)" "Write(src/**)" "Edit(tests/**)" "Write(tests/**)"
)
exit /b %ERRORLEVEL%

:nosession
echo act.cmd: no recorded session (set FWPE_SESSIONS to the folder with act-N.jsonl). Continue with: act.cmd %ACT%
exit /b 0

:usage
echo usage: act.cmd N [backup]    (N = 1..7)
exit /b 2
