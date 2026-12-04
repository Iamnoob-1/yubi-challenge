# BondCore - convenience wrapper over CMake.
# One-command execution: `make run` builds and prices the sample data.

BUILD_DIR := build
CMAKE_FLAGS := -DCMAKE_BUILD_TYPE=Release
ifneq ($(BOOST_ROOT),)
CMAKE_FLAGS += -DBOND_CORE_BOOST_INCLUDE=$(BOOST_ROOT)
endif

.PHONY: all configure build test run bench clean docker

all: build

configure:
	cmake -S . -B $(BUILD_DIR) $(CMAKE_FLAGS)

build: configure
	cmake --build $(BUILD_DIR) -j $$(nproc)

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

# One-command end-to-end execution on sample data (build + price + elasticity demo).
run: build
	./$(BUILD_DIR)/bondcore price --bonds data/sample_bonds.json --settlement 2026-01-15 \
		--curve data/sample_curve.json --cache --out examples/sample_output.json
	./$(BUILD_DIR)/bondcore elasticity --q-ref 1000 --p-ref 98.5 --elasticity 1.2

bench: build
	./$(BUILD_DIR)/bondcore_bench --sizes 1000,10000,100000 --out benchmarks/results.json

docker:
	docker build -t bondcore .
	docker run --rm bondcore

clean:
	rm -rf $(BUILD_DIR)
