# BondCore - reproducible build & execution container.
# Base image and every apt dependency are version-pinned.
FROM ubuntu:22.04

RUN apt-get update && apt-get install -y --no-install-recommends \
      g++=4:11.2.0-1ubuntu1 \
      cmake=3.22.1-1ubuntu1.22.04.2 \
      make=4.3-4.1build1 \
      libboost-dev=1.74.0.3ubuntu7 \
      ca-certificates=20240203~22.04.1 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .

# Build, then run the full test suite at image build time: a container that
# cannot pass the tests does not build.
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j"$(nproc)" \
    && ctest --test-dir build --output-on-failure

# One-command execution: price the sample evaluation data.
CMD ["./build/bondcore", "price", \
     "--bonds", "data/sample_bonds.json", \
     "--settlement", "2026-01-15", \
     "--curve", "data/sample_curve.json", "--cache"]
