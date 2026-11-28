#!/usr/bin/env bash
curl -O https://raw.githubusercontent.com/dylanaraps/neofetch/refs/heads/master/neofetch
patch <../patches/neofetch.patch
chmod +x neofetch
cp -av neofetch ../sysroot/usr/bin/
