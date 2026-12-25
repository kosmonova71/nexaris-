with open('e-image-chooser.c', 'r') as f:
    content = f.read()
old = 'GTK_ICON_SIZE_DIALOG);'
new = ');'
content = content.replace(old, new)
with open('e-image-chooser.c', 'w') as f:
    f.write(content)
print('Done')