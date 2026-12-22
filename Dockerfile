# Compile la version Switch et la version de bureau qui sert aux tests.
FROM devkitpro/devkita64:20260219
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++ libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev libcurl4-openssl-dev \
        ca-certificates pkg-config python3 python3-pil \
    && rm -rf /var/lib/apt/lists/*
