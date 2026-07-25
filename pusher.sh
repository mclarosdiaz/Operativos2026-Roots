#!/bin/bash
# This is a comment
BRANCH=$(git branch --show-current)
echo -e "Haras push commit en $BRANCH \n"

COMMITMSG=$""

read -p "mensaje comit: " COMMITMSG

git add . && git commit -m "$COMMITMSG" && git push
