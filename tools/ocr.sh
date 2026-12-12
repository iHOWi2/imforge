#!/bin/sh
# Text of a screenshot (tesseract, Russian + English), for checking the UI without looking at it:  ocr.sh image [crop WxH+X+Y]
img=$1; crop=${2:-}
if [ -n "$crop" ]; then convert "$img" -crop "$crop" +repage -resize 300% -negate /tmp/ocr_in.png; else convert "$img" -resize 300% -negate /tmp/ocr_in.png; fi
tesseract /tmp/ocr_in.png - -l rus+eng --psm 11 2>/dev/null | grep -v '^\s*$'
