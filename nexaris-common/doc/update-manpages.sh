#!/bin/sh

if [ -x /usr/bin/txt2man ]; then

	txt2man \
		-d "`date -R`" \
		-P nexaris-autogen \
		-t nexaris-autogen \
		-s 1 \
		nexaris-autogen.txt > nexaris-autogen.1

	txt2man \
		-d "`date -R`" \
		-P nexaris-doc-common \
		-t nexaris-doc-common \
		-s 1 \
		nexaris-doc-common.txt > nexaris-doc-common.1

else

	echo "Install txt2man package to update manpages"

fi
