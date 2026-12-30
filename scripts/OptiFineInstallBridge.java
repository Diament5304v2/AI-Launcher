import java.io.File;
import java.lang.reflect.InvocationTargetException;

/** Calls the installer supplied by the user’s official OptiFine download. */
public final class OptiFineInstallBridge {
    public static void main(String[] args) {
        if (args.length != 1) {
            System.err.println("Expected a Minecraft directory.");
            System.exit(2);
        }
        try {
            Class<?> installer = Class.forName("optifine.Installer");
            installer.getMethod("doInstall", File.class).invoke(null, new File(args[0]));
        } catch (InvocationTargetException error) {
            error.getCause().printStackTrace();
            System.exit(1);
        } catch (ReflectiveOperationException error) {
            error.printStackTrace();
            System.exit(1);
        }
    }
}
