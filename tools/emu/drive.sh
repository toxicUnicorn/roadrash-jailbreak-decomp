# drive.sh <cue|name> <prefix>: Time Trial, then driving with throttle and turns, 4 screenshots
# drive.sh <cue|name> <prefix>: Time Trial, далі їзда з газом і поворотами, 4 знімки
export PYTHONIOENCODING=utf-8
T=$(dirname "$0")
PY=${PY:-python}
D="$PY $T/dsdrive.py"
$D kill >/dev/null 2>&1
case "$1" in *.cue) CUE="$1";; *) CUE="$(cd "$T/../.." && pwd -W)/build_nm/$1.cue";; esac
$D start "$CUE" >/dev/null
$PY -c "import time; time.sleep(25)"
$D keys Start Wait:3000 Start Wait:4000 Start Wait:2500 Start Wait:2500 Start Wait:2500 Start Wait:4000
$D keys Cross Wait:2500 Down Down Cross Wait:2500 Cross Wait:22000
$D shot "$(cygpath -w $2_0.png)" >/dev/null
$D keys Cross:6000
$D shot "$(cygpath -w $2_1.png)" >/dev/null
$D keys Cross:3000 Left:1500 Cross:3000
$D shot "$(cygpath -w $2_2.png)" >/dev/null
$D keys Right:2500 Cross:5000 Left:3000
$D shot "$(cygpath -w $2_3.png)" >/dev/null
$D kill >/dev/null 2>&1
echo "screenshots: $2_[0-3].png"
