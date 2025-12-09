FROM harbor.listenai.com/public/arcs-sdk:python-3.10-slim-v1

RUN apt-get update && apt-get install -y \ 
    make \
    doxygen -y \
    build-essential \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/* 

WORKDIR /app

# FROM harbor.listenai.com/listenai/library/alpine:latest 

# RUN apk add --no-cache curl unzip bash sudo 

# RUN cd /opt/ && curl -o ossutil64  https://gosspublic.alicdn.com/ossutil/1.7.6/ossutil64  && chmod +x /opt/ossutil64

# WORKDIR /app





