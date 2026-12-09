#!/bin/bash
UA='Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0 Safari/537.36'
echo "=== os"; . /etc/os-release; echo "$PRETTY_NAME"
for u in https://apt.devkitpro.org/devkitpro-pub.gpg https://apt.devkitpro.org/install-devkitpro-pacman https://pkg.devkitpro.org/packages/ https://github.com/devkitPro/pacman/releases/latest; do
  echo "=== $u"
  echo -n " curl UA:     "; curl -s -o /dev/null -w '%{http_code}\n' -m 15 "$u"
  echo -n " browser UA:  "; curl -s -o /dev/null -w '%{http_code}\n' -m 15 -A "$UA" "$u"
done
echo "=== headers apt.devkitpro.org"; curl -sI -m 15 https://apt.devkitpro.org/devkitpro-pub.gpg | head -15
echo "=== cuerpo 403 (inicio)"; curl -s -m 15 https://apt.devkitpro.org/devkitpro-pub.gpg | head -c 600; echo
echo "=== ip publica / pais"; curl -s -m 10 https://ipinfo.io/country; echo
