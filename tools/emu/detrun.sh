# detrun.sh <cue|name> <Pad_Poll addr> <prefix>
export PYTHONIOENCODING=utf-8
T=$(dirname "$0")
PY=${PY:-python}
D="$PY $T/dsdrive.py"
$D kill >/dev/null 2>&1
case "$1" in *.cue) CUE="$1";; *) CUE="$(cd "$T/../.." && pwd -W)/build_nm/$1.cue";; esac
$D start "$CUE" >/dev/null
$PY -c "import time; time.sleep(25)"
$D keys Start Wait:3000 Start Wait:4000 Start Wait:2500 Start Wait:2500 Start Wait:2500 Start Wait:4000
$PY $T/seedfix.py 800119C0 &
$D keys Cross Wait:2500 Down Down Cross Wait:2500 ${COURSE:+Down Down Down $COURSE Wait:3000 Up Up Up} Cross Wait:12000
wait
$PY $T/padplay.py $2 "$(cygpath -w $3)"
$D kill >/dev/null 2>&1
