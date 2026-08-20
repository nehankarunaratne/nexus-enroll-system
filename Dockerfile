FROM ubuntu:22.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

# 1. Install prerequisites
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    git \
    curl \
    zip \
    unzip \
    tar \
    pkg-config \
    ninja-build \
    && rm -rf /var/lib/apt/lists/*

# 2. Setup VCPKG
WORKDIR /opt
RUN git clone https://github.com/microsoft/vcpkg.git
WORKDIR /opt/vcpkg
RUN ./bootstrap-vcpkg.sh -disableMetrics

# 3. Install required C++ dependencies via VCPKG
# (This will take some time as it compiles the drivers from source)
RUN ./vcpkg install \
    cpp-httplib \
    nlohmann-json \
    mysql-connector-cpp[jdbc] \
    mongo-cxx-driver \
    redis-plus-plus \
    librdkafka \
    jwt-cpp

# 4. Copy project files
WORKDIR /app
COPY . .

# 5. Build the microservices
RUN cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=/opt/vcpkg/scripts/buildsystems/vcpkg.cmake -DCMAKE_BUILD_TYPE=Release
RUN cmake --build build --parallel $(nproc)

# 6. Expose the API Gateway port
EXPOSE 8080

# 7. Start all services (api_gateway + microservices)
RUN chmod +x start_services.sh
CMD ["./start_services.sh"]
