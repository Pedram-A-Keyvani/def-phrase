# start NAME COMMAND...: runs a part of the tests beside the others, when it is among those CHOSEN; it says in SAID how it went
start() {
    name=$1
    shift
    case " $chosen " in *" $name "*) ;; *) return ;; esac
    {
        "$@" >"$said/$name" 2>&1 && how=passed || { how=FAILED; touch "$said/$name.failed"; }
        { echo "== $name: $how"; cat "$said/$name"; } >"$said/$name.whole"
        cat "$said/$name.whole"
    } &
}
