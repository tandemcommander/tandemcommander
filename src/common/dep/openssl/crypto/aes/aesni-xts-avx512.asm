OPTION	DOTNAME
.text$	SEGMENT ALIGN(256) 'CODE'
PUBLIC	aesni_xts_128_encrypt_avx512
PUBLIC	aesni_xts_128_decrypt_avx512

aesni_xts_128_encrypt_avx512::
aesni_xts_128_decrypt_avx512::
DB	00fh,00bh
	DB	0F3h,0C3h		;repret

PUBLIC	aesni_xts_256_encrypt_avx512
PUBLIC	aesni_xts_256_decrypt_avx512

aesni_xts_256_encrypt_avx512::
aesni_xts_256_decrypt_avx512::
DB	00fh,00bh
	DB	0F3h,0C3h		;repret

PUBLIC	aesni_xts_avx512_eligible

aesni_xts_avx512_eligible	PROC PUBLIC
	xor	eax,eax
	DB	0F3h,0C3h		;repret
aesni_xts_avx512_eligible	ENDP


.text$	ENDS
END
