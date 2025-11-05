# /bin/bash
WX_ROBOT_KEY=$1
RELEASE_NAME=$2
RELEASE_URL=$3
DOWNLOAD_URL=$4

WEBHOOK_URL="https://qyapi.weixin.qq.com/cgi-bin/webhook/send?key=$WX_ROBOT_KEY"
CONTENT="[$RELEASE_NAME]($RELEASE_URL) 已发布\n
> [发布详情]($RELEASE_URL)\n
> [版本下载]($DOWNLOAD_URL)\n
"
curl "$WEBHOOK_URL" \
    -H 'Content-Type: application/json' \
    -d "
    {
        \"msgtype\": \"markdown\",
        \"markdown\": {
            \"content\": \"$CONTENT\"
        }
    }
    "
