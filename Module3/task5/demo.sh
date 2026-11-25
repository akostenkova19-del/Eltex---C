#!/bin/sh

make

./ipc_demo producer &
sleep 1

./ipc_demo consumer &
./ipc_demo consumer &
./ipc_demo consumer &

wait