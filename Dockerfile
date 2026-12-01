FROM ubuntu:24.04

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        libgdal-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /mini_sig

COPY . .

RUN rm -rf build && cmake -S . -B build && cmake --build build

CMD ["ls", "-l", "build/libgeoback.a"]