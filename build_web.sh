em++ cpp-src/*.cpp -o rex.js -sEXIT_RUNTIME=0 -sSTACK_SIZE=8MB -sWASM=1 -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker -sEXPORTED_RUNTIME_METHODS=ccall,cwrap -sEXPORTED_FUNCTIONS=_main,_bridge_addTable,_bridge_run_query,_bridge_get_result -std=c++20 -Wall -Wextra -pedantic
mkdir -p app/src/wasm/
mv rex.js app/src/wasm/
mv rex.wasm app/src/wasm/
