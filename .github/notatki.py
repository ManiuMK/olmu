"""Wypisuje z ZMIANY.md opis podanej wersji; brak opisu zatrzymuje wydanie."""
import re, sys
s = open("ZMIANY.md", encoding="utf-8").read()
m = re.search(rf"^## {re.escape(sys.argv[1])}\n(.*?)(?=^## |\Z)", s, re.S | re.M)
if not m: sys.exit(f"Brak opisu wersji {sys.argv[1]} w ZMIANY.md")
sys.stdout.reconfigure(encoding="utf-8"); print(m[1].strip())
