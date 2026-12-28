"""Compress the web page for embedding: gzip_page.py SRC DST"""
import gzip
import sys

with open(sys.argv[1], "rb") as src:
    page = src.read()
with open(sys.argv[2], "wb") as dst:
    dst.write(gzip.compress(page, 9, mtime=0))
