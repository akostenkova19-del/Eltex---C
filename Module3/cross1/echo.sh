#!/bin/bash

make || exit 1

./server &
server_pid=$!
sleep 1

{
    echo "WAAAAAAAGH"
    sleep 1
    echo "ping"
    sleep 2
    echo "WAAAAAAAGH"
    sleep 1
    echo "/exit"
} | ./client 127.0.0.1 52001 &

{
    sleep 2
    echo "ping"
    sleep 3
    echo "/exit"
} | ./client 127.0.0.1 52002 &

wait $!
sleep 1

echo "Повторный запуск первого клиента"

{
    echo "ping"
    sleep 1
    echo "/exit"
} | ./client 127.0.0.1 52001

kill -INT "$server_pid"
wait "$server_pid"