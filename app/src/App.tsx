import React, { useState, useEffect, useLayoutEffect, useRef } from 'react';
import { View, Text, Pressable, StyleSheet, AppRegistry, Storage } from 'react-native';

type Item = { id: number; label: string };

interface ButtonProps {
  label: string;
  onPress: () => void;
}

function Button(props: ButtonProps) {
  return (
    <Pressable onPress={props.onPress} style={styles.button}>
      <Text style={styles.buttonText}>{props.label}</Text>
    </Pressable>
  );
}

function Counter() {
  const [count, setCount] = useState<number>(0);
  const [loaded, setLoaded] = useState<boolean>(false);

  useEffect(() => {
    Storage.getItem('count').then((value: string | null) => {
      if (value !== null) setCount(Number(value));
      setLoaded(true);
    });
  }, []);

  useEffect(() => {
    if (loaded) Storage.setItem('count', String(count));
  }, [count, loaded]);

  return (
    <View style={styles.row}>
      <Button label="-1" onPress={() => setCount(count - 1)} />
      <Text style={styles.count}>{count}</Text>
      <Button label="+1" onPress={() => setCount(count + 1)} />
    </View>
  );
}

function Seconds() {
  const [seconds, setSeconds] = useState<number>(0);

  useEffect(() => {
    const id = setInterval(() => setSeconds((s: number) => s + 1), 1000);
    return () => clearInterval(id);
  }, []);

  return <Text>Running for {seconds} seconds</Text>;
}

function FlexRow() {
  return (
    <View style={styles.flexRow}>
      <View style={[styles.box, { flex: 1, backgroundColor: '#e57373' }]} />
      <View style={[styles.box, { flex: 2, backgroundColor: '#64b5f6', justifyContent: 'center', alignItems: 'center' }]}>
        <Text>2</Text>
      </View>
      <View style={[styles.box, { flex: 1, backgroundColor: '#81c784', justifyContent: 'flex-end', alignItems: 'flex-end' }]}>
        <Text>1</Text>
      </View>
    </View>
  );
}

function List() {
  const [items, setItems] = useState<Item[]>([]);
  const [nextId, setNextId] = useState<number>(1);

  function add() {
    setItems(items.concat({ id: nextId, label: 'Item ' + nextId }));
    setNextId(nextId + 1);
  }

  function remove(id: number) {
    setItems(items.filter((item: Item) => item.id !== id));
  }

  return (
    <View>
      <Button label="Add" onPress={add} />
      {items.map((item: Item) => (
        <Pressable key={item.id} onPress={() => remove(item.id)} style={styles.item}>
          <Text>{item.label}</Text>
        </Pressable>
      ))}
    </View>
  );
}

function Tooltip() {
  const boxRef = useRef(null);
  const [top, setTop] = useState<number>(0);

  useLayoutEffect(() => {
    boxRef.current.measure((x: number, y: number, width: number, height: number) => {
      setTop(y + height);
    });
  }, []);

  return (
    <View>
      <View ref={boxRef} style={styles.tooltipBox}>
        <Text>
          This text is long enough to wrap onto several lines, so the height of this box
          depends on how the text wraps.
        </Text>
      </View>
      <View style={[styles.tooltip, { top: top }]}>
        <Text style={styles.buttonText}>I sit right below the box</Text>
      </View>
    </View>
  );
}

function App() {
  return (
    <View style={styles.root}>
      <Text style={styles.heading}>React Native from scratch</Text>
      <Counter />
      <Seconds />
      <FlexRow />
      <List />
      <Tooltip />
    </View>
  );
}

const styles = StyleSheet.create({
  root: { flex: 1, padding: 16, backgroundColor: '#fafafa' },
  heading: { fontSize: 3, marginBottom: 12 },
  row: { flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', marginBottom: 12 },
  count: { fontSize: 2 },
  button: { backgroundColor: '#333333', padding: 8 },
  buttonText: { color: '#ffffff' },
  flexRow: { flexDirection: 'row', height: 60, marginVertical: 12 },
  box: { padding: 4 },
  item: { padding: 8, backgroundColor: '#eeeeee', marginTop: 4 },
  tooltipBox: { width: 200, padding: 8, backgroundColor: '#fff3c4', marginTop: 12 },
  tooltip: { position: 'absolute', left: 0, backgroundColor: '#333333', padding: 4 },
});

AppRegistry.registerComponent('App', () => App);