CC ?= cc
CFLAGS = -O2 -g -std=c99 -Wall -Wextra -ffp-contract=off -Iinclude -Isrc
ifeq ($(shell uname -s),Darwin)
SHARED_FLAGS = -dynamiclib
else
SHARED_FLAGS = -shared
endif
.PHONY: test test-c test-py arm clean
test:
	@mkdir -p build
	python3 tools/gen_header.py
	@$(MAKE) -j2 test-c test-py
test-c:
	$(CC) $(CFLAGS) test/beat_repeat_test.c -o build/beat_repeat_test
	./build/beat_repeat_test
	python3 tools/gen_golden.py
	$(CC) $(CFLAGS) -fPIC $(SHARED_FLAGS) src/rithmgen.c -o build/rithmgen-host.so -lm
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L test/smoke.c -o build/smoke -ldl
	./build/smoke build/rithmgen-host.so
test-py:
	python3 -m unittest discover -s test
	python3 -c "import json;json.load(open('module.json'))" && echo "module.json ok"
arm:
	./scripts/build.sh
clean:
	rm -rf build
