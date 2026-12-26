import javax.swing.*; import javax.swing.event.*; import java.nio.file.*;
public class SwingApp { public static void main(String[] a) { SwingUtilities.invokeLater(() -> {
    JFrame f = new JFrame("t"); JTextArea t = new JTextArea(10, 50); f.add(t); f.pack(); f.setVisible(true); t.requestFocus(); try { Files.writeString(Path.of(a[0]), ""); } catch (Exception e) {}
    System.out.println("jnu=" + System.getProperty("sun.jnu.encoding") + " locale=" + java.util.Locale.getDefault());
    t.addInputMethodListener(new java.awt.event.InputMethodListener() {
        public void caretPositionChanged(java.awt.event.InputMethodEvent e) {}
        public void inputMethodTextChanged(java.awt.event.InputMethodEvent e) { StringBuilder b = new StringBuilder(); var i = e.getText();
            if (i != null) for (char c = i.first(); c != java.text.CharacterIterator.DONE; c = i.next()) b.append(c);
            System.out.println("IM '" + b + "' committed=" + e.getCommittedCharacterCount()); } });
    t.addKeyListener(new java.awt.event.KeyAdapter() { public void keyTyped(java.awt.event.KeyEvent e) { System.out.println("typed U+" + Integer.toHexString(e.getKeyChar())); } });
    t.getDocument().addDocumentListener(new DocumentListener() {
        void d() { try { Files.writeString(Path.of(a[0]), t.getText()); } catch (Exception e) { e.printStackTrace(); } }
        public void insertUpdate(DocumentEvent e) { d(); } public void removeUpdate(DocumentEvent e) { d(); } public void changedUpdate(DocumentEvent e) {} }); }); } }
