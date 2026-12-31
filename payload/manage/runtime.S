.section .rodata
.balign 16
.global catalog_files_begin
.global catalog_files_end
catalog_files_begin:
.incbin "../ref/catalog/runtime.pack"
catalog_files_end:
.section .note.GNU-stack,"",@progbits
