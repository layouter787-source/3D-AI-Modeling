# REA no desenvolvimento do 3D-AI-Modeling

O [REA](https://github.com/morluto/rea) é usado neste projeto como ferramenta externa de análise e evidência. Não é uma dependência da aplicação Android, não é copiado para `app/` e não é empacotado no APK.

## Limites de utilização

Só analisamos APKs, bibliotecas, dispositivos e artefactos que sejam nossos ou para os quais exista autorização. O REA não é usado para extrair ou copiar código proprietário do Prisma 3D, Blender ou de qualquer outra aplicação sem permissão. As funcionalidades semelhantes são implementadas de forma independente no núcleo C++ e na interface Kotlin deste repositório.

## Fluxo para o nosso próprio APK

Depois de gerar um APK debug com o Android Studio, preparar o fornecedor Android do REA conforme a documentação oficial e verificar o JAR pinado, a análise pode começar por:

```sh
rea inspect-android-package /caminho/para/3D-AI-Modeling-debug.apk
rea search-android-classes /caminho/para/3D-AI-Modeling-debug.apk com.layouter.aimodeling
rea inspect-android-jni-bindings /caminho/para/3D-AI-Modeling-debug.apk
```

As respostas devem ser tratadas como evidência estática: não provam comportamento em runtime nem substituem testes num dispositivo. O objetivo é confirmar o manifesto, a presença das classes Kotlin e as ligações JNI entre `NativeBridge` e `libaimodeling.so`.

## Relação com o editor

O REA ajuda no diagnóstico do artefacto Android. As operações de modelação continuam a viver em `app/src/main/cpp/core/`, com histórico no `Editor`, validação de argumentos no `ToolDispatcher` e renderização no OpenGL ES. A IA chama ferramentas do editor; nunca escreve malha diretamente.
