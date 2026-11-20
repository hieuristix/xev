config:
    cmake -S . -B build -DMAKE_APP_DEMO=ON -DMAKE_APP_CHOO=ON -DMAKE_APP_DEMO_ANIM=ON -DMAKE_TOOL_PAXER=ON -DMAKE_TOOL_BINDER=ON

make target:
    cmake --build build --target {{ if target == "xev" { "xev_core" } else { target } }} -j

run target *args: (make target)
    ./build/{{target}}/bin/{{target}} {{args}}

clean:
    rm -rf build
