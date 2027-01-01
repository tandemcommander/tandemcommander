OPTION	DOTNAME
.text$	SEGMENT ALIGN(256) 'CODE'

PUBLIC	ossl_rsaz_amm52x30_x1_avxifma256
PUBLIC	ossl_rsaz_amm52x30_x2_avxifma256
PUBLIC	ossl_extract_multiplier_2x30_win5_avx

ossl_rsaz_amm52x30_x1_avxifma256	PROC PUBLIC
ossl_rsaz_amm52x30_x2_avxifma256::
ossl_extract_multiplier_2x30_win5_avx::
DB	00fh,00bh
	DB	0F3h,0C3h		;repret
ossl_rsaz_amm52x30_x1_avxifma256	ENDP

.text$	ENDS
END
