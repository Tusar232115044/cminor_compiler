FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ENV PYTHONUNBUFFERED=1

RUN apt-get update && apt-get install -y \
    gcc \
    make \
    python3 \
    curl \
    xz-utils \
    git \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

# Build and install QBE 1.3 from official source (Ubuntu 24.04 apt has no qbe package)
RUN mkdir -p /tmp/qbe-src \
    && (curl -fsSL https://c9x.me/compile/release/qbe-1.3.tar.xz -o /tmp/qbe.tar.xz \
        && tar -xJf /tmp/qbe.tar.xz -C /tmp/qbe-src --strip-components=1 \
        || (rm -rf /tmp/qbe-src && git clone git://c9x.me/qbe.git /tmp/qbe-src)) \
    && make -C /tmp/qbe-src \
    && cp /tmp/qbe-src/qbe /usr/local/bin/qbe \
    && rm -rf /tmp/qbe-src /tmp/qbe.tar.xz

WORKDIR /app
COPY . /app

# Build a fresh Linux x86-64 cminorcc binary inside the container
RUN make clean && make

EXPOSE 8080

CMD ["python3", "ui/server.py"]
