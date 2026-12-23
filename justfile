config mode="--dev":
    @m={{ trim_start_matches(mode, "--") }}; \
    cmake -S . -B build/$m \
      -DCMAKE_BUILD_TYPE=$([ "$m" = "debug" ] && echo Debug || echo Release) \
      -DXEV_DEV=$([ "$m" = "prod" ] && echo OFF || echo ON) \
      -DMAKE_APP_DEMO=ON -DMAKE_APP_CHOO=ON -DMAKE_APP_DEMO_ANIM=ON -DMAKE_APP_EDITOR=ON -DMAKE_TOOL_PAXER=ON -DMAKE_TOOL_BINDER=ON

make target mode="--dev":
    @m={{ trim_start_matches(mode, "--") }}; \
    (test -f build/$m/CMakeCache.txt || just config $m) && \
    cmake --build build/$m --target {{ if target == "xev" { "xev_core" } else { target } }} -j

run target mode="--dev" *args: (make target mode)
    ./build/{{ trim_start_matches(mode, "--") }}/{{target}}/bin/{{target}} {{args}}

clean:
    rm -rf build
