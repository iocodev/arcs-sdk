FROM harbor.listenai.com/public/arcs-sdk:python-3.10-slim-v1

RUN apt-get update && apt-get install -y \ 
    make \
    doxygen -y \
    build-essential \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/* 

WORKDIR /app
