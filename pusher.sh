#!/bin/bash
# This is a comment
BRANCH=$(git branch --show-current)
echo -n "Haras push commit en $BRANCH"

COMMITMSG=$""

read -p "mensaje comit" COMMITMSG

git add . && git commit -m "$COMMITMSG" && git 